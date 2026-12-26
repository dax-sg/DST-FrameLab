-- Appended only by verify_saves.py to the real FastJump chunk. Stock
-- callbacks come from the selected local archive. Engine actions are doubles.
local checks=0
local function test(ok,name)
    assert(ok,name)
    checks=checks+1
end
internals.UpgradeSaveFile=stock_upgrade
internals.DoInitGame=function(data)
    TheWorld=world()
    ModManager:SimPostInit(nil)
    received=data.map.qa and #data.map.qa or 0
end
test(stock_reader()~=nil,"stock reader not recognized")
do
    local sub={value=true,list={1,2,3}}
    TUNING.child=sub
    TUNING.other=sub
    sub.self=sub
    local copies={}
    snapshot={funcs={},input={},input_owners={},mod_config={},tuning_copies=copies,
        tuning=copy_data_table(TUNING,{},foreign_tables(),copies)}
    run_world_init(function()
        sub.value=false
        sub.new="forest"
        TUNING.flag=false
        sub.list[2]=nil
        sub.list[4]=4
        ModManager:SetPostEnv()
        TUNING.child=external
    end)
    sub.late=42
    restore_snapshot()
    test(TUNING.child==sub and sub==TUNING.other and sub.self==sub and external.left==true,"identity")
    test(sub.new==nil and TUNING.flag==nil and sub.value==true and sub.late==42,"field ownership")
    test(#sub.list==3 and sub.list[2]==2 and sub.list[4]==nil,"array")
    test(TUNING.registered==1 and sub.permanent==true,"VM registration")
end
local function status()return DSTFastJump.Diagnostics()end
do
    local seq={}
    register("a",{BeforeLeave=function()
        seq[#seq+1]="a"
        unregister("b")
        register("c",{BeforeLeave=function()seq[#seq+1]="c" end})
    end})
    register("b",{BeforeLeave=function()seq[#seq+1]="b" end})
    notify("BeforeLeave")
    notify("BeforeLeave")
    test(table.concat(seq)=="abac","stable callbacks during mutation")
    unregister("a");unregister("c")
    local transient,base=function()end,function()end
    debug.getregistry().FrameLabStartupTransientV8={[transient]=base}
    rawset(_G,"FrameLabCheckSlot",transient)
    local functions=collect_function_fields()
    test(functions[_G].FrameLabCheckSlot==base,"never restore the startup wrapper")
    rawset(_G,"FrameLabCheckSlot",nil)
    debug.getregistry().FrameLabStartupTransientV8=nil
    local t=10
    FrameLabModuleMetric=function(k)assert(k==1385);t=t+2;return t end
    local req={}
    migration=req
    stamp(req,"begin");stamp(req,"connect");stamp(req,"read")
    publish_times(req,"forest")
    local v=status().last_timings
    test(v.target=="forest" and v.connect==2 and v.read==2,"request timings")
    v.read=0
    test(status().last_timings.read==2,"no shared diagnostics")
    FrameLabModuleMetric=nil
    migration=nil
end
local function check_reset(last,expected)
    local s=status()
    test(s.phase=="idle" and s.last==last,"expected "..last..", got "..s.last.." phase="..s.phase)
    test(s.successful==expected and not migration,"committed count")
end
local function dispatch()
    pending=nil
    local req={phase="queued",world=TheWorld}
    migration=req
    load_map_in_place("sample",req)
    return req
end
local function complete(ok,text)
    local fn=assert(pending)
    fn(ok,text)
    return fn
end
local invalid="return {x="
dispatch()
local old=complete(true,invalid)
check_reset("read_failed",0)
test(resets==1 and timer.cancelled,"deferred parse failure")
old(true,invalid)
test(resets==1,"duplicate")
dispatch()
complete(false,nil)
check_reset("read_failed",0)
test(resets==2,"I/O")
sync=true
dispatch()
sync=false
check_reset("read_failed",0)
test(resets==3 and timer.cancelled,"immediate")
dispatch()
local stale=pending
timer.fn()
check_reset("read_timeout",0)
test(resets==4 and status().map_errors==4,"timeout")
dispatch()
stale(false,nil)
test(status().phase=="reading" and resets==4,"stale after timeout")
stale=pending
OnNetworkDisconnect()
test(timer.cancelled and status().last=="disconnect","disconnect")
dispatch()
stale(false,nil)
test(status().phase=="reading" and resets==4,"stale after disconnect")
complete(true,"return {map={prefab='cave'}}")
check_reset("invalid_meta",0)
dispatch()
complete(true,"return {meta={},ents={},map={prefab='cave'}}")
check_reset("invalid_map",0)
test(removed==0 and #ops==0,"bad shape before retirement")
local function data(prefab,event)
    return 'return {meta={saveversion=5.27},ents={},map={width=1,height=1,prefab="'..prefab..'",tiles="a",topology={ids={},edges={},nodes={},colours={},level_type="CAVE",overrides={specialevent="'..(event or "default")..'"}}}}'
end
local function roundtrip(text)
    ops={}
    dispatch()
    complete(true,text)
    test(timer.cancelled,"timer cleanup")
    return table.concat(ops,",")
end
local function baseline(text)
    local prev=Settings
    Settings=defaults()
    ops={}
    stock_assets("BACKEND",assert(loadstring(text))())
    Settings=prev
    return table.concat(ops,",")
end
local other=data("cave","hallowed_nights")
test(baseline(other):find("_event_backend",1,true),"event control")
test(roundtrip(other)=="" and removed==0,"event handoff")
check_reset("event_change",0)
local cave,forest=data("cave"),data("forest")
local expected=baseline(cave)
test(expected=="load cave,unload forest","stock world delta")
-- Recorded first descent (81702), logical clock only. Pretend the engine
-- delivers map data late. No sockets, real waiting or transport emulation.
do
    local clock,now=rawget(_G,"FrameLabModuleMetric"),0
    local req={phase="connecting",world=TheWorld}
    local before=resets
    local scheduler=staticScheduler.ExecuteInTime
    local deadlines={}
    staticScheduler.ExecuteInTime=function(self,delay,fn)
        deadlines[#deadlines+1]=delay
        return scheduler(self,delay,fn)
    end
    ops={}
    pending=nil
    migration=req
    FrameLabModuleMetric=function(k) assert(k==1385);return now end
    stamp(req,"begin")
    stamp(req,"drain")
    now=8662.355
    LoadMapFile("sample")
    local queued=timer
    LoadMapFile("sample")
    test(#deadlines==1 and deadlines[1]==0 and req.phase=="queued" and not pending,"late map queued once")
    now=now+29.421
    queued.fn()
    local timeout=timer
    test(#deadlines==2 and deadlines[2]==30 and req.phase=="reading" and pending,"timeout scoped to read")
    now=now+38.616
    local done=complete(true,cave)
    test(timeout.cancelled and req.phase=="finished" and not migration,"release before resume")
    local t=status().last_timings
    test(t.target=="cave" and math.abs(t.connect-8662.355)<0.001 and math.abs(t.read-38.616)<0.001,
         "connection delay excluded from map read")
    now=now+9000
    -- Late deliveries during the observed resume gap cannot re-enter or
    -- reset the finished world. The real acknowledgement belongs to DST.
    local committed=TheWorld
    timeout.fn()
    queued.fn()
    done(true,cave)
    test(TheWorld==committed and resets==before and status().successful==1 and not migration,
         "no replay during resume gap")
    test(#deadlines==2 and status().last_timings.connect==t.connect,"no extra timer or time rewrite")
    test(table.concat(ops,",")==expected,"cave assets")
    staticScheduler.ExecuteInTime=scheduler
    FrameLabModuleMetric=clock
end
check_reset("success",1)
test(Settings.current_world_asset=="cave" and Settings.last_world_asset=="cave" and Settings.last_world_extraevents==Settings.current_world_extraevents,"committed cave")
test(roundtrip(forest)=="load forest,unload cave","forest assets")
check_reset("success",2)
test(roundtrip(forest)=="" and Settings.last_world_asset=="forest","same world")
check_reset("success",3)
-- A real VM compiler limit under the *same* guarded callback.
local rows=string.rep("{x=1},",65537)
local large=cave:gsub("width=1","width=1,qa={"..rows.."}")
local initial,message=RunInSandbox(large)
test(initial==nil and message:find("65536 constants",1,true),"true constant limit")
test(roundtrip(large)==expected and received==65537,"oversized jump")
check_reset("success",4)
test(status().map_recoveries==1 and FrameLabSaveStatus().last.jump,"scoped save reader")
test(roundtrip(forest)=="load forest,unload cave","second return")
check_reset("success",5)
local prior=ModManager.RemoveBadMod
local start=resets
failmod=true
roundtrip(cave)
check_reset("mod_init_failed",5)
test(status().reuse_disabled and resets==start+1 and clears==1,"bad mod fallback once")
test(#ModManager.failedmods==0 and ModManager.RemoveBadMod==prior,"restore bad-mod handler")
failmod=false
reuse_disabled=false
local before=removed
badcheck=true
roundtrip(forest)
check_reset("native_preflight",5)
test(status().reuse_disabled and removed==before and #ops==0,"preflight")
badcheck=false
reuse_disabled=false
badcleanup=true
test(roundtrip(forest)=="load forest,unload forest","rollback target load")
check_reset("cleanup_failed",5)
test(status().reuse_disabled and Settings.current_world_asset=="cave" and removed==before+1,"retirement failure")
test(inGamePlay==true,"synchronous handoff")
badcleanup=false
reuse_disabled=false
TheWorld=world()
DSTFastJump.Register("qa",{AfterEnter=function()error("failed observer")end})
roundtrip(forest)
check_reset("after_enter_failed",5)
test(status().reuse_disabled,"observer failure")
local stock=ShardGameIndex.GetSaveDataFile
ShardGameIndex.GetSaveDataFile=function() error("foreign reader called") end
dispatch()
check_reset("reader_unsupported",5)
ShardGameIndex.GetSaveDataFile=stock
test(status().map_errors==5,"read counters")
do
    local saved=staticScheduler.ExecuteInTime
    local n,late,invoked=resets,nil,0
    for _,mode in ipairs({"nil","error"}) do
        staticScheduler.ExecuteInTime=function(_,_,fn)
            late=fn
            if mode=="error" then error("declined") end
        end
        migration={phase="connecting",world=TheWorld}
        LoadMapFile("delayed")
        n=n+1
        test(not migration and resets==n and status().last=="schedule_failed","declined "..mode)
        late()
        test(not migration and resets==n,"late declined callback")
    end
    staticScheduler.ExecuteInTime=saved
    migration={phase="connecting",world=TheWorld}
    LoadMapFile("cancelled")
    local first=timer
    OnNetworkDisconnect()
    test(first.cancelled and not migration,"disconnect cancels queued map")
    local newer={phase="connecting",world=TheWorld}
    migration=newer
    first.fn()
    test(migration==newer and newer.phase=="connecting","old queue cannot affect new request")
    staticScheduler.ExecuteInTime=function(_,_,fn) late=fn;fn() end
    test(next_step(newer,function()invoked=invoked+1 end),"inline scheduler")
    late()
    test(invoked==1 and not newer.step,"one execution per step")
    staticScheduler.ExecuteInTime=saved
    finish_request(newer,"disconnect")
end
do
    -- A scheduler wrapper may invoke its timeout during Cancel. The reader
    -- has already won the request, so the timeout must have no effect.
    local n=resets
    dispatch()
    local active=timer
    function active:Cancel() self.cancelled=true; self.fn() end
    complete(true,"return {map={prefab='cave'}}")
    test(active.cancelled and resets==n+1 and not migration and status().last=="invalid_meta",
         "P12 completion wins a synchronous Cancel callback")
    dispatch()
    active=timer
    function active:Cancel() self.cancelled=true; OnNetworkDisconnect() end
    local prior=removed
    complete(true,cave)
    test(active.cancelled and resets==n+1 and not migration and TheWorld~=nil
        and removed==prior and status().last=="disconnect","P12 cancel stops before asset load")
    local saved=staticScheduler.ExecuteInTime
    local stranded
    staticScheduler.ExecuteInTime=function(_,_,fn)
        stranded={Cancel=function(self) self.cancelled=true end}
        fn()
        return stranded
    end
    dispatch()
    staticScheduler.ExecuteInTime=saved
    test(stranded.cancelled and not migration and resets==n+2 and status().last=="read_timeout",
        "P12 inline timeout releases returned task")
    DSTFastJump.Unregister("qa")
    reuse_disabled=false
    TheWorld=world()
    Settings=defaults()
    local init=internals.DoInitGame
    local calls=0
    internals.DoInitGame=function(...) calls=calls+1;return init(...) end
    local retiring={Cancel=function() OnNetworkDisconnect() end}
    world_tasks[retiring]=true
    roundtrip(cave)
    test(not migration and calls==0 and status().last=="disconnect" and not world_tasks[retiring],
         "P12 disconnect at task retirement cannot start a stale world")
    internals.DoInitGame=init
end
do
    -- A callback may disconnect synchronously, including nested notification
    -- of Fallback. Remaining hooks must not see the retired scene.
    for _,stage in ipairs({"CanReuse","BeforeLeave","AfterEnter"}) do
        local late,fallbacks=0,0
        migration={phase="checking",world=TheWorld,password="temporary"}
        local prior=migration
        register("cancel",{[stage]=function() OnNetworkDisconnect() end})
        register("later",{[stage]=function() late=late+1 end,
                           Fallback=function() fallbacks=fallbacks+1 end})
        local ok=notify(stage,TheWorld)
        test(not ok and late==0 and fallbacks==1 and not migration and
             not prior.password and not prior.world,"disconnect stops "..stage)
        unregister("cancel");unregister("later")
    end
    -- Do not restore over a later mod. Even if that mod has captured the
    -- temporary function it must forward to the previous owner afterwards.
    local original=EntityScript.PushEvent_Internal
    EntityScript.PushEvent_Internal=function(...) return ... end
    local wrapper
    local ok=pcall(with_guarded_events,function()
        local previous=EntityScript.PushEvent_Internal
        wrapper=function(...) return previous(...) end
        EntityScript.PushEvent_Internal=wrapper
        error("intentional teardown exception")
    end)
    test(not ok and EntityScript.PushEvent_Internal==wrapper,"event owner on failure")
    local x,y,z=wrapper(1,nil,3)
    test(x==1 and y==nil and z==3,"event guard retired")
    EntityScript.PushEvent_Internal=original
    local old=ModManager.RemoveBadMod
    ModManager.RemoveBadMod=function(...) return ... end
    local active=ModManager.RemoveBadMod
    ok=pcall(rerun_world_init,function()
        local prior=ModManager.RemoveBadMod
        wrapper=function(...) return prior(...) end
        ModManager.RemoveBadMod=wrapper
        error("intentional init exception")
    end)
    test(not ok and ModManager.RemoveBadMod==wrapper,"manager owner on failure")
    x,y,z=wrapper(4,nil,6)
    test(x==4 and y==nil and z==6,"manager guard retired")
    ModManager.RemoveBadMod=old
end
do
    local replacement=world()
    local initial=world()
    TheWorld=initial
    Settings=defaults()
    local flushed=0
    local saved=FlushEntities
    FlushEntities=function(op)
        if not op then flushed=flushed+1 end
        return saved(op)
    end
    function initial:Remove()
        OnNetworkDisconnect()
        TheWorld=replacement
    end
    local prior=resets
    roundtrip(cave)
    test(TheWorld==replacement and not migration and resets==prior and flushed==0
         and Settings.current_world_asset=="forest","old removal must not clear a replacement world")
    FlushEntities=saved
    -- The source may go away even before player/screen teardown.
    local deactivate=DeactivateWorld
    local temp=world()
    TheWorld=temp
    DeactivateWorld=function() OnNetworkDisconnect();TheWorld=replacement end
    local request={phase="scheduled",world=temp}
    migration=request
    local touched=false
    local front=TheFrontEnd
    TheFrontEnd={screenstack={},ClearScreens=function() touched=true end}
    do_switch(request)
    test(not migration and not touched and TheWorld==replacement,"interrupted deactivation")
    TheFrontEnd,DeactivateWorld=front,deactivate
end
do
    -- A different system can install a new world without a disconnect.
    -- A pending map callback must never retire the new scene.
    local before,oldresets=removed,resets
    local replace=world()
    Settings=defaults()
    TheWorld=world()
    ops={}
    local waiting=dispatch()
    local late,deadline=pending,timer
    TheWorld=replace
    late(true,cave)
    test(TheWorld==replace and not migration and not waiting.world and removed==before and
         deadline.cancelled and #ops==0 and resets==oldresets and status().last=="world_changed",
         "replacement while awaiting map data")
    late(false,nil)
    deadline.fn()
    test(TheWorld==replace and resets==oldresets,"retired map callback stays inert")
    TheWorld=world()
    dispatch()
    TheWorld=replace
    timer.fn()
    test(not migration and resets==oldresets and status().last=="world_changed",
        "old read timeout cannot reload a replacement")
    TheWorld=world()
    local r={phase="draining",world=TheWorld,password="transient"}
    local old=FlushEntities
    local touched=false
    FlushEntities=function(...) touched=true;return old(...) end
    migration=r
    TheWorld=replace
    finish_switch(r)
    FlushEntities=old
    test(not touched and not migration and not r.password and not r.world and
        status().last=="world_changed","no flush after ownership transfer")
    TheWorld=world()
    Settings=defaults()
    local load=TheSim.LoadPrefabs
    function TheSim:LoadPrefabs(...)
        local result=load(self,...)
        TheWorld=replace
        return result
    end
    local delta=roundtrip(cave)
    TheSim.LoadPrefabs=load
    test(TheWorld==replace and not migration and removed==before and
         delta=="load cave,unload cave" and Settings.current_world_asset=="forest" and
         status().last=="world_changed","replacement during target preload")
    -- Unloading the old asset can also invoke a mod callback.
    -- An interrupted commit must not overwrite the replacement Settings.
    TheWorld=world()
    Settings=defaults()
    local unload=TheSim.UnloadPrefabs
    function TheSim:UnloadPrefabs(names)
        unload(self,names)
        if names[1]=="forest" then
            TheWorld=replace
            Settings=defaults()
        end
    end
    local journal=roundtrip(cave)
    TheSim.UnloadPrefabs=unload
    test(TheWorld==replace and not migration and Settings.current_world_asset=="forest"
        and journal=="load cave,unload forest,unload cave" and resets==oldresets,
        "old commit overwrote active Settings")
    -- A third-party Cancel can re-enter the disconnect handler while the
    -- terminal path is already cancelling an old request.
    TheWorld=world()
    migration={phase="connecting",world=TheWorld}
    LoadMapFile("pending-map")
    function timer:Cancel() OnNetworkDisconnect() end
    LoadMapFile("superseding-map")
    test(not migration and resets==oldresets,"no vanilla handoff after nested disconnect")
end
do
    -- A previous build or another mod can own the optional diagnostics.
    -- Both dispatch outcomes must still hand off exactly once.
    local previous=FrameLabSaveStatus
    local malformed="return {map={prefab='cave'}}"
    local resets_before=resets
    FrameLabSaveStatus=function() return {reads="error"} end
    roundtrip(malformed)
    test(not migration and resets==resets_before+1 and status().last=="invalid_meta"
        and status().map_result=="untracked","invalid diagnostic cannot strand validation")
    dispatch()
    local late=pending
    timer.fn()
    late(true,malformed)
    test(not migration and resets==resets_before+2 and status().last=="read_timeout"
        and status().map_result=="read_failed","invalid diagnostic cannot strand timeout")
    local traps,serial=0,0
    local untrusted={__index=function() traps=traps+1;error("foreign status") end}
    FrameLabSaveStatus=function()
        serial=serial+1
        return {reads=serial,last=setmetatable({jump=true},untrusted)}
    end
    roundtrip(malformed)
    test(not migration and traps==0 and status().map_result=="untracked" and status().map_bytes==0,
        "never index a foreign last record")
    FrameLabSaveStatus=function() return setmetatable({},untrusted) end
    roundtrip(malformed)
    test(not migration and traps==0 and resets==resets_before+4,"status proxy cannot trap a read")
    FrameLabSaveStatus=function() OnNetworkDisconnect(); return {reads=0} end
    dispatch()
    test(not migration and not pending and resets==resets_before+4,"disconnect in optional diagnostic")
    FrameLabSaveStatus=previous
end
do
    -- Preserve the original HUD teardown and limit deferred retirement to
    -- positively dead widgets that still refer to the original instance.
    local name="screens/playerhud"
    local saved,old=package.loaded[name],staticScheduler.ExecuteInTime
    local destroyed=0
    local hud={OnDestroy=function(self,...)
        destroyed=destroyed+1
        rawget(self,"inst").widget=nil
        return ...
    end}
    package.loaded[name]=hud
    hook_player_hud()
    local function make(alive)
        local item={inst={entity={IsValid=function() return alive end}},marker="present",children={}}
        item.inst.widget=item
        return item
    end
    local root=make(false)
    local live,protected,bad,replaced=make(true),make(false),make(false),make(false)
    local denied,invalid,detached=make(false),make(false),{marker="present"}
    setmetatable(protected,{__metatable=false})
    bad.inst.entity=false
    invalid.inst.entity.IsValid=function() error("foreign entity") end
    root.children={root,live,protected,bad,replaced,denied,invalid,detached,false,live}
    local original=root.inst
    local x,y,z=hud.OnDestroy(root,11,nil,33)
    test(destroyed==1 and x==11 and y==nil and z==33 and root.marker=="present",
        "cycles, shared children and original OnDestroy return values")
    for _,item in ipairs({live,protected,bad,replaced,invalid}) do item.inst.widget=nil end
    replaced.inst=make(false).inst
    local retire=timer.fn
    retire()
    test(rawget(root,"marker")==nil and root.inst==original and root:GetParent()==nil,
        "ordinary retired HUD hollowed after destruction")
    test(protected.marker=="present" and getmetatable(protected)==false and bad.marker=="present"
        and invalid.marker=="present","protected and unknown entities stay intact")
    test(live.marker=="present" and replaced.marker=="present" and denied.marker=="present"
        and detached.marker=="present","live, replaced and unowned widgets stay intact")
    live.inst.entity.IsValid=function()return false end
    retire()
    test(live.marker=="present","retirement task only runs once")
    local late
    function staticScheduler:ExecuteInTime(_,fn)
        late=fn
        fn()
        error("decline after retaining callback")
    end
    local item=make(false)
    hud.OnDestroy(item)
    late()
    test(destroyed==2 and item.marker=="present","failed scheduler leaves HUD alone")
    package.loaded[name]=saved
    staticScheduler.ExecuteInTime=old
end
do
    local name="TMIP/itemlistcontrol"
    local saved=package.loaded[name]
    package.loaded[name]=true
    test(require(name)==true,"side-effect-only require")
    local foreign=setmetatable({},{__index=function()error("not our module")end})
    package.loaded[name]=foreign
    test(require(name)==foreign and rawget(foreign,"Init")==nil,"leave incompatible modules intact")
    local hits=0
    local control={Init=function(self,...)
        hits=hits+1
        self.list={hits}
        return ...
    end}
    package.loaded[name]=control
    test(require(name)==control,"compatible module returned unmodified")
    local a,b={},{}
    control.Init(a)
    control.Init(b)
    test(hits==1 and a.list==b.list,"ordinary cached list")
    local x,y,z=control.Init(b,1,nil,3)
    test(hits==2 and x==1 and y==nil and z==3 and a.list~=b.list,"custom Init arguments use original method")
    package.loaded[name]=saved
end
do
    local saved,post,prior=TheInput,orig_SetPostEnv,snapshot
    local function prepare(processor)
        TheInput={onkey=processor}
        local owner={}
        snapshot={funcs={},input=copy_input_handlers(owner),input_owners=owner}
    end
    local registered,called={},0
    prepare({events={}})
    orig_SetPostEnv=function()
        called=called+1
        TheInput.onkey.events[99]={[registered]=true}
    end
    ModManager:SetPostEnv()
    test(owns_input() and snapshot.input.onkey[99][registered],"keep valid input handler")
    prepare(nil)
    orig_SetPostEnv=function()
        called=called+1
        TheInput.onkey={events={[13]={[registered]=true}}}
    end
    ModManager:SetPostEnv()
    test(called==2 and not owns_input() and TheInput.onkey.events[13][registered],"late input processor")
    prepare({events={}})
    ModManager:SetPostEnv()
    test(called==3 and not owns_input() and TheInput.onkey.events[13][registered],"replacement input processor")
    prepare(setmetatable({},{__index=function() error("foreign input proxy") end}))
    ModManager:SetPostEnv()
    test(called==4 and not owns_input(),"unknown input layout keeps GamePostInit")
    prepare({events={[13]=false}})
    test(not owns_input(),"unknown handler layout")
    TheInput,orig_SetPostEnv,snapshot=saved,post,prior
end
-- P17. Model the state boundaries only. No UI or dedicated process is started.
do
    local world0,player0,game0,chat0=TheWorld,rawget(_G,"ThePlayer"),inGamePlay,rawget(_G,"ChatHistory")
    local prior,done=resets,status().successful
    local function request(phase)
        return {phase=phase,world=TheWorld,password="sample",ip="offline",netid="fixture",
            joined=true,map={}}
    end
    local function clean(r)
        return r.disconnected and r.phase=="finished" and not r.world and not r.password
            and not r.ip and not r.netid and not r.map and not r.step and not r.read_timer
    end
    ChatHistory={join_server="mock"}
    local first=request("scheduled")
    migration=first
    local callbacks=0
    test(next_step(first,function() callbacks=callbacks+1 end),"schedule pending handoff")
    local scheduled=timer
    TheWorld=nil;ThePlayer=nil;inGamePlay=false
    OnNetworkDisconnect()
    test(clean(first) and scheduled.cancelled and not migration and not ChatHistory.join_server,
        "cancelled load releases scheduler and connection state")
    TheWorld=world()
    local other=request("connecting")
    migration=other
    scheduled.fn()
    test(callbacks==0 and migration==other and other.phase=="connecting","late load after new scene")
    OnNetworkDisconnect()
    test(clean(other) and not migration,"second scene can exit independently")
    TheWorld=world0;inGamePlay=true
    local reading=dispatch()
    local reader,watch=pending,timer
    reading.joined=true;reading.password="sample";reading.ip="offline";reading.map={}
    test(reading.phase=="reading" and type(reader)=="function","active read")
    -- Character selection owns a scene with no live player. The delayed read
    -- and timeout must never consume that scene or advance a later handoff.
    TheWorld=world();ThePlayer=nil;inGamePlay=false
    local selection=TheWorld
    OnNetworkDisconnect()
    test(clean(reading) and watch.cancelled and not migration,"selection releases read")
    local later=request("checking")
    migration=later
    reader(true,cave);watch.fn()
    test(migration==later and later.phase=="checking" and TheWorld==selection and not ThePlayer
        and resets==prior and status().successful==done,"late map and timeout after selection")
    OnNetworkDisconnect()
    test(clean(later) and not migration,"selection can exit")
    TheWorld,ThePlayer,inGamePlay,ChatHistory=world0,player0,game0,chat0
end
return string.format("%d checks, 5 commits, %d resets, 1 over-limit jump",checks,resets)
