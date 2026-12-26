local function install_find()
    local util=require("jit.util")
    local info,bc,key=util.funcinfo,util.funcbc,util.funck
    local raw,getmt,kind,env=G.rawget,G.getmetatable,G.type,G.getfenv
    local walk,equal=raw(G,"ipairs"),G.rawequal
    local old=raw(G,"FindEntity")
    local dbg=raw(G,"debug")
    local up=kind(dbg)=="table" and raw(dbg,"getupvalue")
    local loaded=raw(pkg,"loaded")
    if kind(loaded)~="table" or info(raw).ffid~=12 or info(getmt).ffid~=8 or
       info(walk).ffid~=7 or info(equal).ffid~=14 or info(kind).ffid~=3 or
       info(env).ffid~=10 then return false end
    if kind(up)~="function" or info(up).ffid~=135 then up=nil end
    local patterns={
    brains={"scripts/brain.lua",106,157,2,0,
        {569,33620536,131087,-2146499752,66358,132370,67240770,-2147088824,133177,133419,
         134613308,198713,133433,134613308,50529862,2146960978,825,1067,50398268,809,
         66614,132665,67241026,-2146433208,117705017,151324985,592658,151390521,33687874,589839,
         -2146891176,117705017,592658,151456057,33687874,589838,-2147284648,50332438,526649,151193404,
         50530118,2146305874,66601,197906,67113,-2145582003,526393,134678584,526649,2603,
         151456316,527122,134809913,16910658,527122,134875449,33687874,589839,-2146760104,723510,
         33622594,592385,-2146760104,3090,789049,527634,593426,17041986,-2147153320,-2147218856,
         3090,854585,527634,16976450,2145584207,65611},
        {"tickwaiters","pairs","updaters","instances","inst","entity","IsValid","IsAsleep","_safe_updaters","OnUpdate","GetSleepTime","GetTickTime","Sleep","Hibernate"}},
    asleep={"scripts/entityscript.lua",1498,1500,1,0,
        {313,66322,16843065,33685826,65811,131404},
        {"entity","IsAwake"}},

    find={"scripts/simutil.lua",31,42,6,0,
        {10,-2144663976,2066,1593,33687106,393231,-2144991400,67129,395282,100795961,
         67241538,198966,592658,151259449,396306,462098,527890,69394,200722,266514,
         332306,34146626,330294,592914,67242562,-2146366120,3588,-2146496680,235278137,987410,
         252120889,33689410,983055,-2146889640,522,-2147086504,134930,921874,4626,33754946,
         983055,-2147413928,134732,50531653,2146241874,65611},
        {"IsValid","Transform","GetWorldPosition","TheSim","FindEntities","ipairs","entity","IsVisible"}},
    index={"scripts/class.lua",28,34,2,0,
        {566,1042,66855,33751618,33620536,522,-2147351720,33620794,131916,131894,
         1298,33686338,50398008,131916},
        {"rawget","_","getmetatable"}},
    test={"scripts/components/eater.lua",288,302,3,0,
        {266,-2144730280,16778041,50398009,778,-2144992424,131894,132370,67240770,-2145384872,
         198710,461330,33687618,264199,-2146367400,133174,117770809,67242050,-2146825384,69394,
         17173817,462887,790802,269553702,33754434,851983,-2147348904,134443,134476,50531141,
         2146700114,-2146826152,68114,17172537,461607,461842,185338662,33753154,524303,-2147350184,
         133163,133196,50529861,2145257042,65611},
        {"components","edible","ipairs","type","table","types","HasTag","edible_"}},
    can={"scripts/components/eater.lua",320,322,2,0,
        {1042,569,66834,67129,262724,585},
        {"TestFood","caneat"}},
    tag={"scripts/entityscript.lua",572,574,2,0,
        {569,132114,33620537,66834,197188,585},
        {"entity","HasTag"}},
    edible={"scripts/brains/rabbitbrain.lua",31,37,2,0,
        {16777785,33620537,132114,33686073,1298,33751618,131087,-2145778856,569,33751609,
         131087,-2146041000,1042,262713,328999,33751618,131086,-2146631080,1042,393785,
         33686082,131087,-2146761896,1042,459321,33686082,66834,17236793,33686338,197124,
         -2147351976,66091,-2147417256,131627,131660},
        {"components","eater","CanEat","bait","HasTag","planted","IsOnPassablePoint","GetCurrentPlatform"}},
    infused={"scripts/brains/spiderbrain.lua",92,102,1,0,
        {786,313,66599,33751362,65551,-2147221160,131385,16974137,267,-2147352232,
         65835,131404,131385,16974137,66322,17039673,33685826,65550,-2147352232,65835,
         131404,131371,131404},
        {"HasTag","spider_spitter","components","acidinfusible","IsInfused"}},
    avoid={"scripts/brains/spiderbrain.lua",112,128,2,1,
        {557,66578,33686082,131086,-2147351976,66091,131660,16777785,33620537,33686073,
         522,-2147351720,516,-2147351720,66347,131916,66834,16974649,1554,263990,
         117770041,33817410,196623,-2146892712,16778041,50398009,197906,50725689,33686338,196622,
         -2147351720,66347,131916,131883,131916},
        {"components","combat","target","IsNear","TUNING","SPIDER_SPITTER_MELEE_RANGE","InCooldown"}},
}

    local function same(f,s,t)
        if kind(f)~="function" or env(f)~=G then return false end
        t=t or info(f)
        if not t or t.source~=s[1] or t.linedefined~=s[2] or t.lastlinedefined~=s[3] or
           t.params~=s[4] or t.upvalues~=s[5] or t.isvararg or
           (s==patterns.brains and (t.nconsts~=1 or key(f,0)~=1)) or (s~=patterns.brains and t.nconsts~=0) or
           t.bytecodes~=#s[6]+1 or t.gcconsts~=#s[7] then return false end
        for i=1,#s[6] do if bc(f,i)~=s[6][i] then return false end end
        for i=1,#s[7] do if key(f,-i)~=s[7][i] then return false end end
        return true
    end

    local function install_roster()
        local manager,actor=raw(G,"BrainWrangler"),raw(G,"EntityScript")
        local iter=raw(G,"pairs")
        if kind(manager)~="table" or kind(actor)~="table" or info(iter).ffid~=5 then return end
        local update,sleep=raw(manager,"Update"),raw(actor,"IsAsleep")
        if not same(sleep,patterns.asleep) or not same(update,patterns.brains) then return end
        local function run(self,tick,...)
            if env(update)~=G or kind(self)~="table" or G.pairs~=iter then return update(self,tick,...) end
            -- Keep wakeups, queue mutation and all decisions in script order.
            local due=self.tickwaiters[tick]
            if due then
                for brain in G.pairs(due) do
                    self.updaters[brain]=true
                    self.instances[brain]=self.updaters
                end
                self.tickwaiters[tick]=nil
            end
            local count=-1
            if G.pairs==iter then
                count=q(902,raw(self,"updaters"),raw(self,"_safe_updaters"),actor,sleep,
                        "inst","entity","__index","IsAsleep","IsValid","IsAwake","Entity") or -1
            end
            local use_hints=count>=0
            if count<0 then
                count=0
                for b in G.pairs(self.updaters) do
                    if b.inst.entity:IsValid() and not b.inst:IsAsleep() then
                        count=count+1
                        self._safe_updaters[count]=b
                    end
                end
            end
            for i=1,count do
                if use_hints and (i-1)%8==0 then
                    q(903,raw(self,"_safe_updaters"),i,count,"inst","bt","root",
                          "components","sg","Transform","entity","Physics",
                          "combat","locomotor","children","status","lastresult")
                end
                local b=self._safe_updaters[i]
                self._safe_updaters[i]=nil
                b:OnUpdate()
                local delay=b:GetSleepTime()
                if not delay then
                    self:Hibernate(b)
                elseif delay>G.GetTickTime() then
                    self:Sleep(b,delay)
                end
            end
        end
        manager.Update=run
        return true
    end
    if q(103)==1 then
        local ok,on=G.pcall(install_roster)
        ai_queue=ok and on or false
    end
    G.print("[FrameLab] BrainQueue="..(ai_queue and "1" or "0"))
    if q(102)~=1 or not same(old,patterns.find) then return false end

    local edible_proto,avoid,infused,retired
    local can,test,index,tag
    local function food_methods()
        local class=raw(loaded,"components/eater")
        if kind(class)~="table" then return end
        local c,t,i=raw(class,"CanEat"),raw(class,"TestFood"),raw(class,"__index")
        if same(c,patterns.can) and same(t,patterns.test) and same(i,patterns.index) then
            can,test,index=c,t,i
        end
    end
    local function threat_methods()
        local class=raw(G,"EntityScript")
        if kind(class)~="table" then return end
        local m=raw(class,"HasTag")
        if same(m,patterns.tag) then tag=m end
    end
    food_methods()
    threat_methods()
    local function accept(fn,food)
        if kind(fn)~="function" then return end
        if food then
            local t=info(fn)
            if not t or not t.proto then return end
            if edible_proto~=t.proto then
                if not same(fn,patterns.edible,t) then return end
                if not can then food_methods() end
                edible_proto=t.proto
            end
            return can~=nil
        end
        if not up or retired then return end
        if avoid and avoid~=fn then return end
        if not avoid then
            if not same(fn,patterns.avoid) then return end
            local _,f=up(fn,1)
            if not same(f,patterns.infused) then return end
            if not tag then threat_methods() end
            avoid,infused=fn,f
        end
        -- Some tracing VMs keep a specialized copy of a closed upvalue.
        -- Once another mod has rewritten this closure, leave even restored
        -- versions on the original call site for the rest of this world.
        local _,current=up(fn,1)
        if current~=infused then retired=true;return end
        return tag~=nil
    end
    local function prefix(list,inst,fn,food)
        if G.rawget~=raw or G.getmetatable~=getmt or env(fn)~=G then return 0 end
        local c,t,m
        if food then
            if env(index)~=G or env(test)~=G or env(can)~=G then return 0 end
            c,t,m=can,test,index
        else
            local _,now=up(fn,1)
            if now~=infused then retired=true;return 0 end
            if env(tag)~=G or env(now)~=G then return 0 end
            m=tag
        end
        return q(901,list,inst,c,t,m,"entity","components","edible","eater","__index","__eq",
                 "__metatable","IsVisible","HasTag","_","CanEat","TestFood","caneat","spider_spitter","Entity") or 0
    end
    local function find(inst,r,fn,must,cant,one,...)
        if must~=nil or one~=nil or fn==nil or (cant==nil and (retired or (avoid and avoid~=fn))) or env(old)~=G then
            return old(inst,r,fn,must,cant,one,...)
        end
        -- A changed closure must leave this wrapper before even the first
        -- four candidates. Otherwise an early hit could hide the rewrite.
        if cant==nil and avoid and fn==avoid then
            local _,current=up(fn,1)
            if current~=infused then
                retired=true
                return old(inst,r,fn,must,cant,one,...)
            end
        end
        if inst~=nil and inst:IsValid() then
            local x,y,z=inst.Transform:GetWorldPosition()
            local list=G.TheSim:FindEntities(x,y,z,r,must,cant,one)
            local it=G.ipairs
            local step,t,k=it(list)
            -- Leave very short searches and early hits on the Lua path.
            if it==walk and k==0 and equal(t,list) and kind(list)=="table" and getmt(list)==nil then
                for i=1,4 do
                    local v=raw(list,i)
                    if v==nil then return end
                    if v~=inst and v.entity:IsVisible() and fn(v,inst) then return v end
                end
                k=4
                if raw(list,9)~=nil then
                    local food=cant~=nil
                    if (not food or (kind(cant)=="table" and raw(cant,1)=="INLIMBO" and raw(cant,2)=="outofreach")) and
                       accept(fn,food) then k=k+prefix(list,inst,fn,food) end
                end
            end
            for _,v in step,t,k do
                if v~=inst and v.entity:IsVisible() and fn(v,inst) then return v end
            end
        end
    end
    if raw(G,"FindEntity")~=old then return false end
    G.rawset(G,"FindEntity",find)
    return true
end
if q(36)==1 and q(16)==0 and (q(102)==1 or q(103)==1) and G.type(AddSimPostInit)=="function" then
    AddSimPostInit(function()
        if not (G.TheWorld and G.TheWorld.ismastersim) then return end
        local ok,on=G.pcall(install_find)
        ai_find=ok and on or false
        G.print("[FrameLab] FindEntity="..(ai_find and "1" or "0"))
    end)
end
end
