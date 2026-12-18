-- Ephemeral offline session. Run at a tick boundary, in one Lua call.
local function aiqa()
    local out={tests={},ok=false,details={}}
    local owned={}
    local fast=FindEntity
    local function fnup(f,name)
        local names={}
        for i=1,128 do
            local k,v=debug.getupvalue(f,i)
            if k==nil then break end
            if k==name then return v end
            names[#names+1]=k
        end
        error(name.." not found among "..table.concat(names,","))
    end
    local function run()
        local old=fnup(fast,"old")
        local player=AllPlayers[1]
        local x,_,z=player.Transform:GetWorldPosition()
        assert(TheWorld.ismastersim and player:IsValid() and player.HUD==nil)
        local function make(name,u,v)
            local ent=assert(SpawnPrefab(name),name)
            owned[#owned+1]=ent
            ent.Transform:SetPosition(x+u,0,z+(v or 0))
            return ent
        end
        local function picksite()
            for distance=0,10,2 do
                for dx=-distance,distance,2 do
                    for dz=-distance,distance,2 do
                        local X,Z=x+dx,z+dz
                        local ok=true
                        for _,dir in ipairs({0,-2,2,3,4,-4}) do
                            if not TheWorld.Map:IsPassableAtPoint(X+dir,0,Z) then ok=false end
                        end
                        if ok then x,z=X,Z;return true end
                    end
                end
            end
        end
        assert(picksite(),"need walkable ground")
        out.x,out.z=x,z
        local rabbit=make("rabbit",0)
        local spider=make("spider",0)
        local clutter={}
        for i=1,36 do clutter[i]=make("treasurechest",i*.02,.07) end
        local eat=fnup(require("brains/rabbitbrain").OnStart,"EatFoodAction")
        local threat=fnup(require("brains/spiderbrain").OnStart,"AcidInfusedSpitter_ShouldRunAway")
        local predicate,ban,range
        FindEntity=function(actor,r,fn,must,cant,one)
            assert(actor==rabbit and must==nil and one==nil)
            predicate,ban,range=fn,cant,r
        end
        local ok,err=pcall(eat,rabbit)
        FindEntity=fast
        assert(ok,tostring(err))
        assert(predicate and threat and ban)
        local function pack(...)return {n=select("#",...),...} end
        local function check(name,who,fn,exclude,r,expect)
            local a=pack(old(who,r,fn,nil,exclude))
            local b=pack(fast(who,r,fn,nil,exclude))
            local eq=a.n==b.n and rawequal(a[1],b[1])
            local e=expect==nil or (expect==false and a.n==0) or rawequal(a[1],expect)
            local obs=a[1] and (a[1].prefab or "other") or "none"
            out.tests[#out.tests+1]={case=name,same=eq,arity=a.n,result=obs,expected=e}
            assert(eq and e,name.." expected differs or different actor: "..obs)
            return a[1]
        end
        local q0=FrameLabSnapshot()
        local function food(n,v)return check(n,rabbit,predicate,ban,math.min(5,range),v)end
        food("no food",false)
        check("ordinary spider",spider,threat,nil,8,false)
        local q1=FrameLabSnapshot()
        out.details.candidates=#TheSim:FindEntities(x,0,z,5,nil,ban)
        out.details.clutterEdible=clutter[1].components.edible~=nil
        out.details.foodcount=q1[90]-q0[90]
        out.details.guards=q1[94]-q0[94]
        out.details.tails=q1[96]-q0[96]
        out.details.foodfail=q1[92]-q0[92]
        out.details.threatfail=q1[93]-q0[93]
        assert(out.details.foodfail>0 and out.details.threatfail>0,"fast path inactive")
        local carrot=make("carrot",3)
        food("one late edible",carrot)
        local other=make("carrot",-3)
        local nearest=food("equal distance")
        local remaining=nearest==carrot and other or carrot
        assert(nearest==carrot or nearest==other)
        nearest:Hide()
        food("hidden first",remaining)
        nearest:Show()
        nearest:AddTag("planted")
        food("planted first",remaining)
        nearest:RemoveTag("planted")
        nearest:AddTag("outofreach")
        food("excluded first",remaining)
        nearest:RemoveTag("outofreach")
        nearest:Remove()
        food("removed first",remaining)
        local near=make("carrot",.015)
        food("early first",near)
        near:Remove()
        local eater=rabbit.components.eater
        local oldCan=eater.CanEat
        local list={}
        eater.CanEat=function(self,item)
            list[#list+1]=item.GUID
            return oldCan(self,item)
        end
        local a=old(rabbit,5,predicate,nil,ban)
        local prior=table.concat(list,",")
        list={}
        local b=fast(rabbit,5,predicate,nil,ban)
        eater.CanEat=nil
        assert(a==b and a==remaining and #list>8 and prior==table.concat(list,","),"mod callback order")
        out.details.mod_calls=#list
        food("mod override restored",remaining)
        local spitter=make("spider_spitter",0)
        local infuse=spitter.components.acidinfusible
        local combat=spitter.components.combat
        local target=make("pigman",7)
        combat.target=target
        infuse.IsInfused=function()return true end
        check("active spitter with target",spitter,threat,nil,10,target)
        infuse.IsInfused=nil
        check("no longer infused",spitter,threat,nil,10,false)
        combat.target=nil
        spider.HasTag=function(self,name)
            if name=="spider_spitter" then return true end
            return EntityScript.HasTag(self,name)
        end
        spider.components.acidinfusible.IsInfused=function()return true end
        spider.components.combat.target=target
        check("late mod HasTag",spider,threat,nil,10,target)
        spider.HasTag=nil
        spider.components.acidinfusible.IsInfused=nil
        spider.components.combat.target=nil
        check("ordinary spider restored",spider,threat,nil,10,false)
        local q2=FrameLabSnapshot()
        out.details.food_rejects=q2[92]-q0[92]
        out.details.threat_rejects=q2[93]-q0[93]
        out.details.guards=q2[94]-q0[94]
        out.details.tails=q2[96]-q0[96]
        -- Exercise the real in-game Update closure with a disposable manager.
        -- Every actor uses a real DST Entity. Only the test brains log calls.
        local manager=BrainWrangler()
        local newUpdate=BrainWrangler.Update
        local oldUpdate=fnup(newUpdate,"update")
        local calls={}
        local subjects={player,rabbit,spider,spitter,target,remaining,clutter[2]}
        local users={}
        local function note(v)calls[#calls+1]=v end
        local function work(self)note(self.id) end
        local function wait(self)
            if self.id%13==0 then return false end
            return self.id%7==0 and .3 or 0
        end
        for i=1,384 do
            local k={id=i,inst=subjects[1+(i-1)%#subjects],OnUpdate=work,
                GetSleepTime=i%11==0 and function()return nil end or wait}
            users[i]=k
            manager.updaters[k]=i%4~=0
            manager._safe_updaters[i]=false
        end
        for i=1,#users do manager._safe_updaters[i]=nil end
        manager.Sleep=function(self,b,d)assert(d==.3);note(-b.id)end
        manager.Hibernate=function(self,b)note(0);note(-b.id)end
        local function simulate(f)
            calls={}
            f(manager,1000)
            local log=table.concat(calls,",")
            return log,#calls
        end
        local function both_queues(label,expectnative)
            local a,na=simulate(oldUpdate)
            local first=FrameLabSnapshot()
            local b,nb=simulate(newUpdate)
            local last=FrameLabSnapshot()
            local used=last[98]-first[98]==1
            local fallback=last[101]-first[101]==1
            local ans={same=a==b,stock=na,test=nb,native=used,fallback=fallback,active=last[100]-first[100]}
            out.details[label]=ans
            assert(na>0 and a==b and na==nb and used==expectnative and fallback~=expectnative,label)
        end
        both_queues("queue",true)
        rabbit.IsAsleep=function()note(99999);return true end
        both_queues("queue_hook",false)
        rabbit.IsAsleep=nil
        both_queues("queue_restored",true)
        local late=make("treasurechest",1)
        users[363].inst=late
        late:Remove()
        both_queues("queue_removed",true)
        out.ok=true
    end
    local ok,err=pcall(run)
    FindEntity=fast
    local cleaned=true
    for i=#owned,1,-1 do
        local e=owned[i]
        if e:IsValid() and not pcall(e.Remove,e) then cleaned=false end
    end
    if not ok then out.error=tostring(err) end
    out.cleaned=cleaned
    return out
end

return aiqa
