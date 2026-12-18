local function pack(...) return {count=select("#",...), ...} end
local round=0
local function both(expected,...)
    round=round+1
    local a=pack(stock(...))
    local b=pack(FindEntity(...))
    if not (a.count==b.count and b.count==(expected~=nil and 1 or 0)) then error(debug.traceback("case "..round.." expected "..tostring(expected).." stock="..a.count.."/"..tostring(a[1]).." fast="..b.count.."/"..tostring(b[1]))) end
    assert(a[1]==b[1] and b[1]==expected)
end
if setting then
    local native=q
    local useFind=setting=="find" or setting=="other_queue"
    local useQueue=setting=="queue"
    if setting=="other_queue" then
        BrainWrangler.Update=function() return "third party" end
    end
    local before=BrainWrangler.Update
    q=function(k,...)
        if k==102 then return useFind and 1 or 0 end
        if k==103 then return (useQueue or setting=="other_queue") and 1 or 0 end
        return native(k,...)
    end
    boot()
    local snap=FrameLabSnapshot()
    assert(snap.ai==useFind and snap.brain_queue==useQueue)
    assert((stock~=FindEntity)==useFind and (BrainWrangler.Update~=before)==useQueue)
    print("AI opt out/override",setting,"OK")
    return
end
if prior then
    local function before(...) return nil,"wrapped",select("#",...) end
    FindEntity=before
    boot()
    local t=pack(FindEntity(1,2,3,nil,4,5,nil))
    assert(FindEntity==before and t.count==3 and t[2]=="wrapped" and t[3]==7)
    assert(FrameLabSnapshot().brain_queue and BrainWrangler.Update~=oldBrain)
    print("prior override OK")
    return
end
boot()
assert(FrameLabSnapshot().ai==true and FindEntity~=stock,"adapter not active")
local function entity(tag,visible,valid)
    local o=setmetatable({components={},entity=make_entity(visible~=false,valid~=false,tag)},EntityScript)
    return o
end
function EntityScript:IsValid()return not self.dead end
function EntityScript:IsOnPassablePoint()return not self.water end
function EntityScript:GetCurrentPlatform()return self.platform end
function EntityScript:IsNear()return false end
local caller=entity()
caller.Transform={GetWorldPosition=function()return 2,3,5 end}
caller.components.eater=EaterClass(caller)
local eater=caller.components.eater
local cant={"INLIMBO","outofreach"}
local list={caller}
for i=2,321 do list[i]=entity(nil,i%8~=0) end
function TheSim:FindEntities(x,y,z,r,m,c,o)
    assert(x==2 and y==3 and z==5)
    return list
end
do
    local newBrain=BrainWrangler.Update
    assert(newBrain~=oldBrain)
    function GetTickTime()return 1/30 end
    local calls={}
    local function note(v)calls[#calls+1]=v end
    local function update(self)note(self.id) end
    local function wait(self)
        if self.id%12==0 then return nil end
        return self.id%3==0 and 0.125 or 0
    end
    local manager=BrainWrangler()
    manager.Sleep=function(_,b,t)assert(t==0.125);note(-b.id) end
    manager.Hibernate=function(_,b)note(0);note(-b.id) end
    local users={}
    -- Structural hints must not invoke a replaced accessor or follow
    -- userdata. Real decisions and every nested lookup are still in Lua.
    local poison={__index=function()error("extra __index")end,
                  __newindex=function()error("extra __newindex")end}
    for i=1,2112 do
        local v=entity()
        v.entity=make_entity(true,i%11~=0,nil,i%13==0)
        local b={id=i,inst=v,OnUpdate=update,GetSleepTime=wait}
        if i%5==0 then
            b.bt=setmetatable({},poison)
        elseif i%4==0 then
            b.bt={root=setmetatable({status="RUNNING"},poison)}
            v.components=setmetatable({locomotor={}},poison)
        elseif i%3==0 then b.bt={root=false}
        else b.bt="other" end
        users[i]=b
        manager._safe_updaters[i]=false
    end
    for i=1,#users do manager._safe_updaters[i]=nil end
    local function run(fn,tick)
        calls={}
        fn(manager,tick)
        assert(next(manager._safe_updaters)==nil)
        return table.concat(calls,",")
    end
    local function compare(want,empty)
        local hits,hints=q(98),q(105)
        local expected=run(oldBrain,22)
        if empty then manager._safe_updaters={} end
        local actual=run(newBrain,22)
        assert(actual==expected,"changed brain callback order")
        assert((q(105)>hints)==want,"bad prefetch state")
        if q(98)~=hits+(want and 1 or 0) then error(debug.traceback("wrong queue path want="..tostring(want).." hits="..hits.." result="..q(98).." fallback="..q(101))) end
    end
    for i=1,641 do manager.updaters[users[i]]=i%7~=0 end
    compare(true)
    local nn=q(105)
    -- Invalid hint parameters fail closed without changing Lua state.
    q(903);q(903,{},0,0)
    for _,pair in ipairs({{-1,3},{0,50},{8,2},{1,2049},{1,0/0},{1,1/0}}) do
        q(903,manager._safe_updaters,pair[1],pair[2],"inst","bt","root","components","sg",
               "Transform","entity","Physics","combat","locomotor","children","status","lastresult")
    end
    assert(q(105)==nn)
    for n=1,70 do
        for i=1,9 do
            manager.updaters[users[1+(i*293+n*113)%674]]=nil
            manager.updaters[users[1+(i*277+n*73)%681]]=true
        end
        compare(true)
    end
    -- Replaced hooks on an entity and on the method table.
    for i=1,641 do manager.updaters[users[i]]=true end
    users[591].inst.IsAsleep=function()note(10000);return false end
    compare(false);users[591].inst.IsAsleep=nil
    local saved=Entity.IsValid
    Entity.IsValid=function(self)note(20000);return saved(self) end
    compare(false);Entity.IsValid=saved
    local live=manager.updaters
    setmetatable(live,{__index=function()return false end})
    compare(false);setmetatable(live,nil)
    local p=pairs
    pairs=function(t)return p(t) end;compare(false);pairs=p
    local prev=manager._safe_updaters
    manager._safe_updaters={};compare(false,true);manager._safe_updaters=prev
    for _,v in ipairs(users) do manager.updaters[v]=true end
    compare(false)
    -- Hit both sides of the admission limits with the exact Lua order.
    for _,size in ipairs({0,1,63,64,65,2047,2048,2049}) do
        manager.updaters={}
        for i=1,size do manager.updaters[users[i]]=i%7~=0 end
        local seen=q(99)
        local admitted=size>=64 and size<=2048
        compare(admitted)
        assert(q(99)-seen==(admitted and size or 0))
    end
    print("Queue boundaries 63/64/65, 2047/2048/2049 and empty OK")
    manager.updaters={}
    for i=1,500 do manager.updaters[users[i]]=true end
    -- Queue is frozen before the first brain removes its peers. A new
    -- brain added during a callback only runs on the next update.
    local due={[users[501]]=true}
    local function walk_mutating(fn)
        manager.updaters[users[501]]=nil
        manager.tickwaiters[22]=due
        manager.instances[users[501]]=due
        manager.updaters[users[4]]=true;manager.updaters[users[502]]=nil
        local lead
        for key in pairs(manager.updaters) do
            if key.inst.entity:IsValid() and not key.inst:IsAsleep() then lead=key;break end
        end
        local ran4,ran502=0,0
        for i=1,502 do
            users[i].OnUpdate=function(self)
                if self==lead then
                    manager.updaters[users[4]]=nil
                    manager.updaters[users[502]]=true
                end
                if self.id==4 then ran4=ran4+1 end
                if self.id==502 then ran502=ran502+1 end
            end
        end
        run(fn,22)
        assert(ran4==1 and ran502==0 and manager.tickwaiters[22]==nil)
        assert(manager.instances[users[501]]==manager.updaters)
    end
    walk_mutating(oldBrain)
    walk_mutating(newBrain)
    print("Brain queue",q(98),q(99),q(100),q(101),"same order, wake/sleep, removal, late overrides OK")
end

local function feed(a,...)return both(a,caller,20,food,nil,cant,nil,...) end
local function threat(a) return both(a,caller,8,avoid) end
feed(nil)
threat(nil)
print("prefix",q(90),q(91),q(92),q(93),q(94),q(95),q(96),q(97))
assert(q(92)==317 and q(93)==317 and q(95)==2 and q(97)==634,"native negative branch")
local function meal(visible)
    local v=entity("edible_SEEDS",visible)
    v.components.edible={}; v.components.bait={}
    return v
end
list[41]=meal(false)
list[200]=meal(true);list[212]=meal(true)
feed(list[200]);list[200].water=true;feed(list[212]);list[200].water=false
list[200].platform={};feed(list[212]);caller.platform=list[200].platform;feed(list[200])
list[41]=entity();caller.platform=nil;list[200].platform=nil
list[40]=entity(nil,true,false);feed(list[200])
list[40]=entity()
print("food cases OK")
-- Callback effects, nested queries and post-install changes.
local fast=FindEntity
local count=0
local function custom(f)
    local seen={}
    list[5]=entity()
    list[19]=entity()
    local deleting=list[19]
    local function rule(v,actor)
        assert(actor==caller)
        seen[#seen+1]=v
        if v==list[2] then
            -- The result list survives deletion from the live world.
            deleting.dead=true; deleting.entity=make_entity(true,false)
            local before=list
            list={caller,list[200]}
            assert(f(caller,20,food,nil,cant)==list[2])
            list=before
        end
        assert(v~=deleting)
        if v==list[28] then return true,"unused" end
    end
    local got=pack(f(caller,20,rule,nil,cant,nil))
    assert(got.count==1 and got[1]==list[28] and deleting.dead)
    local ids={}
    for i,v in ipairs(seen) do
        for j,x in ipairs(list) do if v==x then ids[i]=j;break end end
    end
    return table.concat(ids,",")
end
local first=custom(stock)
assert(first==custom(fast));list[19]=entity()
local function got(f,v)
    local z=pack(f(caller,20,food,nil,cant))
    assert(z.count==(v==nil and 0 or 1) and z[1]==v)
end
local short=list[4]
local before=short.components
local function fake_bait()
    local v=meal(true)
    list[4]=v
    return v
end
-- A component metatable can supply a food object with no raw edible field.
local bait=fake_bait()
bait.components.edible=nil
setmetatable(bait.components,{__index=function(_,k)
    if k=="edible" then count=count+1;return true end
end})
feed(bait);assert(count==2);list[4]=short
-- Exercise property lookups beyond the four ordinary Lua candidates.
-- Stop at the first unknown item; do not precompute the rest of the list.
do
    for _,slot in ipairs({5,8,9,33,128,199}) do
        local prev=list[slot]
        local hits,skips=count,q(92)
        list[slot]=bait
        feed(bait)
        assert(count==hits+2,"component reader bypassed")
        assert(q(92)-skips==slot-5,"unexpected scan past a custom component")
        list[slot]=prev
    end
    local function onread(f)
        local orig,late=list[15],list[16]
        local candidate=meal(true)
        local watched=entity()
        local touched=0
        setmetatable(watched.components,{__index=function(_,k)
            if k=="edible" then
                touched=touched+1
                list[16]=candidate
            end
        end})
        list[15]=watched
        got(f,candidate)
        assert(touched==1 and list[16]==candidate)
        list[15],list[16]=orig,late
    end
    onread(stock)
    onread(fast)
    print("Late property lookup and callback-induced result mutation OK")
end
-- Override on the eater, class, property table and __index. Do not miss
-- a callback, including when it removes a previously chosen entity.
local saved=EaterClass.CanEat
local function with_hook(f)
    local calls={}
    local old=list[200]
    local function replace(self,v)
        assert(self==eater)
        calls[#calls+1]=v
        if v==list[10] then old.dead=true;old.entity=make_entity(true,false) end
        return saved(self,v)
    end
    eater.CanEat=replace
    got(f,list[212])
    assert(calls[1]==list[2] and calls[#calls]==list[212] and old.dead)
    for _,v in ipairs(calls) do assert(v~=old) end
    old.dead=nil; old.entity=make_entity(true,true,"edible_SEEDS")
    eater.CanEat=nil
    return #calls
end
assert(with_hook(stock)==with_hook(fast))
local n=0
local function intercept(self,v)
    n=n+1
    return v==short or saved(self,v)
end
short.components.bait=true
EaterClass.CanEat=intercept
feed(short);assert(n==6);EaterClass.CanEat=saved
n=0
local test=EaterClass.TestFood
EaterClass.TestFood=function(self,v,t)
    n=n+1
    return v==short or test(self,v,t)
end
feed(short);assert(n==6);EaterClass.TestFood=test
n=0
eater._.CanEat={intercept}
feed(short);assert(n==6);eater._.CanEat=nil
n=0
local idx=EaterClass.__index
EaterClass.__index=function(e,k)
    if k=="CanEat" then return intercept end
    return idx(e,k)
end
feed(short);assert(n==6);EaterClass.__index=idx
short.components.bait=nil;assert(short.components==before)
-- A replacement visibility method can reveal new food mid-query.
local vis=Entity.IsVisible
local function watch_visible(f)
    local seen=0
    local extra=meal(true)
    local old=list[51]
    Entity.IsVisible=function(o)
        seen=seen+1
        if seen==17 then list[51]=extra end
        return vis(o)
    end
    got(f,extra)
    list[51]=old
    Entity.IsVisible=vis
    return seen
end
assert(watch_visible(stock)==watch_visible(fast))
-- Keep the caller's iterator, holes, equality checks and arity.
local walk=ipairs
ipairs=function(t)
    if t~=list then return walk(t) end
    local function step(xs,i)
        if i==0 then return 212,xs[212] end
    end
    return step,t,0
end
feed(list[212]);ipairs=walk
local off=list[8];list[8]=nil;feed(nil);list[8]=off
n=0
EntityScript.__eq=function(a,b)n=n+1;return false end
feed(list[200]);assert(n>0);EntityScript.__eq=nil
local replacement=entity()
local holder={__index=EntityScript}
setmetatable(replacement,holder)
local saved4=list[4]
list[4]=replacement;feed(list[200]);list[4]=saved4
caller.dead=true;feed(nil);caller.dead=nil
both(nil,nil,20,food,nil,cant)
-- The special spider really can choose a hunter. Both tag rewrites and
-- upvalue rewrites invalidate the simple negative case.
local ordinary=caller.entity
TUNING={SPIDER_SPITTER_MELEE_RANGE=2}
local acid={IsInfused=function()return true end}
local combat={target=list[53],InCooldown=function()return true end}
caller.components.acidinfusible=acid; caller.components.combat=combat
caller.entity=make_entity(true,true,"spider_spitter")
threat(list[53])
caller.entity=ordinary
threat(nil)
local tag=EntityScript.HasTag
caller.HasTag=function(s,t)return t=="spider_spitter" end
threat(list[53]);caller.HasTag=nil
local htag=Entity.HasTag
Entity.HasTag=function(s,t)return t=="spider_spitter" end
threat(list[53]);Entity.HasTag=htag

local function check_replacement()
    -- LuaJIT can keep a compiled copy of an immutable, then rewritten upvalue.
    -- Compare against the actual stock call site before flushing any traces.
    local _,infused=debug.getupvalue(avoid,1)
    local before=q(91)
    debug.setupvalue(avoid,1,function()return true end)
    local target=combat.target
    combat.target=list[2]
    local shortA=pack(stock(caller,8,avoid))
    local shortB=pack(fast(caller,8,avoid))
    assert(shortA.count==shortB.count and shortA[1]==shortB[1] and q(91)==before,"changed early hunter")
    combat.target=target
    local alt=pack(stock(caller,8,avoid))
    local observed=pack(fast(caller,8,avoid))
    assert(alt.count==observed.count and alt[1]==observed[1] and q(91)==before,"changed callback differs from host")
    if not jit.status() then assert(alt.count==1 and alt[1]==combat.target) end
    print("replaced callback stock/fast",alt.count,observed.count)
    debug.setupvalue(avoid,1,infused)
    local orig=pack(stock(caller,8,avoid))
    local trial=pack(fast(caller,8,avoid))
    assert(orig.count==trial.count and orig[1]==trial[1] and q(91)==before,"restored upvalue differs from host")
    print("restored callback stock/fast",orig.count,trial.count)
    jit.flush()
    threat(nil)
    -- Repeat after clearing traces only in the isolated, standalone test VM.
    debug.setupvalue(avoid,1,function()return true end)
    jit.flush()
    threat(list[53])
    debug.setupvalue(avoid,1,infused)
    jit.flush()
    threat(nil)
end
if early_change then check_replacement();return end
-- A wrapper installed after this mod still gets the right argument count.
local wrapped=FindEntity
FindEntity=function(...)
    assert(select("#",...)==8)
    local v=pack(wrapped(...))
    return v.count,v[1],77
end
local ar,v,tail=FindEntity(caller,20,food,nil,cant,nil,3,nil)
assert(ar==1 and v==list[200] and tail==77)
FindEntity=fast
local boom={}
local function explode()error(boom)end
local ok,why=pcall(fast,caller,1,explode)
assert(not ok and why==boom)
-- Repeated, deterministic changes in order, visibility, validity, food
-- placement, list length, and actor state. Preserve first match or no values.
local state=117
local function rnd(k)state=(state*48271)%2147483647;return 1+state%k end
local savedlist=list
local bank={}
for i=1,402 do bank[i]=entity(nil,i%9~=0,i%103~=0) end
local hidden=meal(false)
local good=meal(true)
local cases=0
for z=1,400 do
    list={}
    local m=rnd(343)
    for i=1,m do list[i]=bank[rnd(#bank)] end
    list[rnd(m)]=caller
    local expected
    if z%2==0 then
        list[rnd(m)]=hidden
        list[rnd(m)]=good
        expected=good
    end
    feed(expected)
    threat(nil)
    cases=cases+2
end
list=savedlist
assert(q(94)>0 and q(96)>0 and q(92)>1000 and q(93)>1000)
print("AI differential",jit.status(),cases,"randomized comparisons",q(92),q(93),"guard",q(94),"tail",q(96))

check_replacement()
