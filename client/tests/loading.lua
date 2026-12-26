-- Run from the client source tree. Only DLL and DST boundaries are simulated.
local count = 0
local function check(ok, msg)
    count = count + 1
    assert(ok, msg)
end
local function base(client)
    return client and "localmod/FrameLabClient/" or "../server/localmod/FrameLab/"
end
local function metadata(client)
    local expected = {FastJoin=1, FastProfile=0}
    if client then
        expected.FastJump, expected.FastAssets = 0, 1
        expected.FastWorkers, expected.FastMemory = 2, 256
    end
    local info = {}
    setfenv(assert(loadfile(base(client).."modinfo.lua")), info)()
    check(info.version == (client and "1.15.0" or "1.12.0"), "mod version")
    for _, opt in ipairs(info.configuration_options) do
        if opt.name:match("^Fast") then
            check(expected[opt.name] ~= nil and opt.default == expected[opt.name], opt.name)
            expected[opt.name] = nil
            local found = false
            for _, item in ipairs(opt.options) do
                check(type(item.data) == "number", "numeric option")
                if item.data == opt.default then found = true end
            end
            check(found, "default selectable")
            if opt.name == "FastProfile" then check(opt.hover:find("LOADPROF_OUT",1,true), "profile directory") end
        end
    end
    check(next(expected) == nil, "missing options")
end

local function run(client, config, expected, mode)
    local ctx = {is_windows=true, has_luajit=true, is_client=client}
    local scope, order, posts = {}, {}, {}
    local state = {deltas=0, resets=0, releases=0, registrations=0}
    local owner = {modname=client and "FrameLabClient" or "FrameLab"}
    ctx.mod_env=owner
    if config then
        function owner.GetModConfigData(key, local_only)
            if key:match("^Fast") then scope[#scope+1] = key..tostring(local_only) end
            if mode == "getter" then error("config unavailable") end
            return config[key]
        end
    end
    local function sink(msg, status)
        if msg == "[FrameLabLoading]" then state.printed = status end
        if msg:find("client_ms=", 1, true) then state.deltas = state.deltas+1 end
    end
    local function q(key)
        if key == 0 or key == 36 or key == 48 or key == 942 or (key == 16 and client) then return 1 end
        if mode=="r3" then
            if key==1381 then return 81704 end
        if key==932 then return 11500 end
            if key==930 or key==934 or key==953 or key==933 or key==950 then return 1 end -- installed, waiting on frame
            if key==951 or key==952 or key==949 then
                state.last_control=key
                state.enabled=key==951
                state.controls=(state.controls or 0)+1
                return 1
            end
            if key==954 then return state.enabled and 1 or 0 end
        end
        if key == 749 then return 3 end
        if key == 740 then state.resets=state.resets+1 end
        if key == 941 then state.releases=state.releases+1 end
        return 0
    end
    local dll = "C:/Test/mods/"..owner.modname..(client and "/FrameLabClient.dll" or "/FrameLabWorld.dll")
    local paths = {}
    local function loadlib(path, name)
        paths[#paths+1] = path
        if name == "luaopen_framelab_dst" then
            return function(role)
                check(role == client, "role")
                order[#order+1]="core"
                return q
            end
        end
        if name ~= "luaopen_framelab_loading" then error("unknown export") end
        if mode == "missing" then return nil,"missing" end
        if mode == "resolve" then error("loadlib error") end
        return function(...)
            order[#order+1]="loading"
            state.args={...}
            if mode == "throw" then error("init error") end
            if mode == "invalid" then return false end
            if mode=="policy" then return "join=1" end
            if mode=="changed" then return "ready",client and "FastJoin,FastMemory" or "FastProfile" end
            return "ready"
        end
    end
    local g=setmetatable({CWD="C:/Test/data", print=sink, package={loadlib=loadlib},
        TheSim={GetTick=function()return 10 end}}, {__index=_G})
    local env=setmetatable({GLOBAL=g, print=sink, AddSimPostInit=function(fn) posts[#posts+1]=fn end}, {__index=_G})
    local gate={relocations={}, injectors={}}
    ctx.game_lua_injector=gate
    local registry={DSTFastCatalogConnectV5=function(fn) state.allows=fn end}
    g.debug={getregistry=function() return registry end}
    g.DSTFastLoading={FrameLabOwner="framelab.windows.v6",Diagnostics=function() return "ok" end}
    local api={Register=function(id, hooks)
        state.id, state.hooks=id, hooks
        state.registrations=state.registrations+1
        return true
    end}
    if mode ~= "late" then g.DSTFastJump=api end
    local function start()
        setfenv(dofile("tests/package_entry.lua")(base(client).."plugin_main.lua"), env)(ctx)
    end
    start()
    start()
    check(#paths==2 and paths[1]==dll and paths[2]==dll, "one DLL and no double init")
    local absent = mode=="missing" or mode=="resolve"
    check(table.concat(order, ",")== (absent and "core" or "loading,core"), "invoke loader before core")
    local status=({policy="join=1",missing="unavailable",resolve="initialization failed",throw="initialization failed",
                   invalid="invalid status"})[mode] or "ready"
    check(g.FrameLabLoadingStatus()==status and state.printed==status, "status API")
    check(g.FrameLabSnapshot().loading==status and g.FrameLabSnapshot()[0]==1, "ordinary entry survived")
    local cfg=g.FrameLabCompatibility()
    check(cfg.restart_required==(mode=="changed"),"selective restart flag")
    if mode=="changed" then
        check(cfg.restart_options==(client and "FastJoin,FastMemory" or "FastProfile"),"pending settings reported")
    end
    if not absent then
        check(#state.args==#expected,"argument count")
        for i,v in ipairs(expected) do check(state.args[i]==v, "argument "..i) end
        if config then
            local keys = client and {"FastJoin","FastJump","FastAssets","FastWorkers","FastMemory","FastProfile"}
                or {"FastJoin","FastProfile"}
            check(#keys==#scope, "config count")
            for i,k in ipairs(keys) do check(scope[i]==k..tostring(client), "role option "..i) end
        end
    end
    if mode=="policy" then
        check(g.FrameLabLoadingDiagnostics==g.DSTFastLoading.Diagnostics, "diagnostic owner")
        check(state.allows and state.allows("sample"),"ordinary path")
        gate.relocations.sample="other"
        check(not state.allows("sample"),"redirected")
        gate.relocations={}
        gate.injectors.sample=function() end
        check(not state.allows("sample"),"patched")
        gate.injectors=nil
        check(not state.allows("sample"),"unknown policy")
    else
        check(state.allows==nil and g.FrameLabLoadingDiagnostics==nil,"no foreign catalog")
    end
    if mode == "late" then
        check(state.registrations==0,"wait for API")
        g.DSTFastJump=api
    end
    if not client or expected[2]==0 then check(state.registrations==0,"no unwanted hooks") end
    function state.enter(w,p)
        g.TheWorld,g.ThePlayer=w,p
        for _,post in ipairs(posts) do post() end
    end
    return g,state
end

for _,client in ipairs({true,false}) do
    local defaults=client and {1,0,1,2,256,0} or {1,0,0,0,0,0,1}
    metadata(client)
    run(client,nil,defaults)
    run(client,nil,defaults,"policy")
    run(client,nil,defaults,"changed")
    run(client,{FastJoin=-1,FastJump="1",FastAssets=2,FastWorkers=2.5,FastMemory=513,FastProfile=true},defaults)
    for _,mode in ipairs({"getter","missing","resolve","throw","invalid"}) do run(client,{},defaults,mode) end
    run(client,{FastJoin=0,FastAssets=0,FastProfile=1},client and {0,0,0,2,256,1} or {0,0,0,0,0,1,1})
end

-- The optional prewarm can only resolve the enabled local owner's own DLL.
for _,client in ipairs({true,false}) do
    for _,case in ipairs({"active","disabled","workshop","unsafe","worldgen","denied"}) do
        local calls,worker,assets,mb=0,nil,nil,nil
        local folder=({workshop="workshop-100",unsafe="../test"})[case] or "Test_Local"
        local configuredScope,invoked
        local g=setmetatable({CWD="C:/Test/data/",print=function() end},{__index=_G})
        if case=="worldgen" then g.WORLDGEN_MAIN=true end
        g.package={loadlib=function(name,api)
            calls=calls+1
            invoked={name,api}
            if case=="denied" then return nil end
            return function(n,a,m) worker,assets,mb=n,a,m return true end
        end}
        local env=setmetatable({GLOBAL=g,modname=folder, AddSimPostInit=function() end,
            GetModConfigData=function(k,scope)
                configuredScope=scope
                if k=="FastJoin" then return case=="disabled" and 0 or 1 end
                if k=="FastWorkers" then return 4 end
                if k=="FastAssets" then return 1 end
                if k=="FastMemory" then return 128 end
            end},{__index=_G})
        setfenv(assert(loadfile(base(client).."modmain.lua")),env)()
        if case=="active" or case=="denied" then
            check(calls==1 and configuredScope==client,"local prewarm config")
            check(invoked[1]=="C:/Test/mods/Test_Local/"..(client and "FrameLabClient.dll" or "FrameLabWorld.dll"),"owner")
            check(invoked[2]=="luaopen_framelab_prewarm","prewarm export")
            check(case=="denied" and worker==nil or case=="active" and worker==(client and 4 or 2),"worker argument")
            if case=="active" then
                if client then check(assets==1 and mb==128,"early resource settings")
                else check(assets==nil and mb==nil,"no renderer settings on dedicated server") end
            end
        else
            check(calls==0,"skip prewarm "..case)
        end
    end
end

-- Simulate migration without relying on onremove being sent for every old entity.
local function actor()
    local a={events={},tasks=0,components={},watches=0,HUD={}}
    function a:IsValid() return true end
    function a:ListenForEvent(event, fn)
        local list=self.events[event] or {}
        list[fn]=true
        self.events[event]=list
    end
    function a:RemoveEventCallback(event,fn) self.events[event][fn]=nil end
    function a:StartWallUpdatingComponent(cmp)
        check(not self.components[cmp],"component once")
        self.components[cmp]=true
        self.watches=self.watches+1
    end
    function a:StopWallUpdatingComponent(cmp)
        check(self.components[cmp],"remove once")
        self.components[cmp]=nil
        self.watches=self.watches-1
    end
    function a:DoPeriodicTask()
        self.tasks=self.tasks+1
        return {Cancel=function() self.tasks=self.tasks-1 end}
    end
    a.DoStaticPeriodicTask=a.DoPeriodicTask
    return a
end

for _,mode in ipairs({"early","late"}) do
    local g,s=run(true,{FastJoin=0,FastJump=1,FastAssets=0,FastWorkers=8,FastMemory=64,
                        HighViewBloom=1,CpuSplit=1,SceneryMesh=2},{0,1,0,8,64,0},mode)
    local old
    for n=1,3 do
        local world,player=actor(),actor()
        s.enter(world,player)
        s.enter(world,player)
        check(s.registrations==1 and s.id=="framelab.windows.client", "single registration")
        if old then
            for fn in pairs(old.events.onremove) do fn() end
            s.hooks.AfterEnter(world)
        end
        check(world.tasks==2 and player.watches==1, "per-world CPU, mesh, bloom")
        g.c_framelab_sample(3)
        check(player.watches==2, "sample started")
        g.c_framelab()
        check(s.deltas==n-1, "fresh counter baseline")
        g.c_framelab()
        check(s.deltas==n, "in-world delta")
        local resets=s.resets
        s.hooks.BeforeLeave(world)
        s.hooks.BeforeLeave(world)
        check(s.resets==resets+1 and s.releases==n, "one mesh reset and CPU release")
        check(player.watches==0 and world.tasks==0, "retire components and tasks")
        check(next(player.events.onremove)==nil and not g.FrameLabSnapshot().bloom.attached, "detach old world")
        old=world
    end
    s.hooks.Fallback("test")
    g.c_framelab()
    check(s.deltas==3, "no delta after fallback")
end
local function listeners(w)
    local n=0
    for _,list in pairs(w.events) do for _ in pairs(list) do n=n+1 end end
    return n
end
for _,mode in ipairs({"early","late"}) do
    local g,s=run(true,{FastJoin=0,FastJump=1,FastAssets=0,FastWorkers=8,FastMemory=64,
                        HighViewBloom=1,CpuSplit=1,SceneryMesh=2},{0,1,0,8,64,0},mode)
    local world,player=actor(),actor()
    s.enter(world,player)
    local before=listeners(world)
    s.hooks.Fallback("source_veto")
    check(world.tasks==2 and player.watches==1 and listeners(world)==before,"pre-leave veto")
    g.c_framelab_sample(3)
    for _,why in ipairs({"save_failed","schedule_failed","cleanup_failed","save_failed"}) do
        s.hooks.BeforeLeave(world)
        s.hooks.BeforeLeave(world)
        check(world.tasks==0 and player.watches==0,"suspended")
        s.hooks.Fallback(why)
        s.hooks.Fallback(why)
        check(world.tasks==2 and player.watches==2 and g.FrameLabSnapshot().bloom.attached,"restore once on "..why)
        check(listeners(world)==before,"listener count stable")
    end
    s.hooks.BeforeLeave(world)
    world.IsValid=function() return false end
    s.hooks.Fallback("load_failed")
    check(world.tasks==0 and player.watches==0,"do not resurrect invalid world")
    local w2,p2=actor(),actor()
    s.enter(w2,p2)
    s.hooks.BeforeLeave(w2)
    local w3,p3=actor(),actor()
    s.enter(w3,p3)
    s.hooks.Fallback("stale")
    check(w2.tasks==0 and p2.watches==0 and w3.tasks==2 and p3.watches==1,"new world untouched")
    s.hooks.BeforeLeave(w3)
    for fn in pairs(w3.events.onremove) do fn() end
    s.hooks.Fallback("removed")
    check(w3.tasks==0 and p3.watches==0,"onremove cancels restoration")
end
do
    local g,s=run(true,{R3Batch=1,FastJump=1,HighViewBloom=2,CpuSplit=1,SceneryMesh=2},
        {1,1,1,2,256,0},"r3")
    local w,p=actor(),actor()
    s.enter(w,p)
    local n=listeners(w)
    check(s.enabled and w.tasks==1 and p.watches==1,"R3 and bloom with no R2")
    for _,enable in ipairs({true,false,true}) do
        check(g.FrameLabRenderControl(enable),"change R3 state")
        local start=s.controls
        s.hooks.BeforeLeave(w)
        s.hooks.BeforeLeave(w)
        check(not s.enabled and s.controls==start+1 and p.watches==0 and w.tasks==0,"R3 suspended once")
        check(s.last_control==952,"in-place migration preserves ES2 sources")
        s.hooks.Fallback("save_failed")
        s.hooks.Fallback("schedule_failed")
        check(s.controls==start+2 and s.enabled==enable,"preserve R3 pause state on rollback")
        check(n==listeners(w) and w.tasks==1 and p.watches==1,"no stale R3 listener")
    end
    s.hooks.BeforeLeave(w)
    local w2,p2=actor(),actor()
    s.enter(w2,p2)
    s.hooks.AfterEnter(w2)
    s.hooks.Fallback("late")
    check(s.enabled and w.tasks==0 and w2.tasks==1 and p2.watches==1,"new R3 session independent")
end
print("FrameLab loading and migration checks",count)
dofile("tests/compatibility181.lua")
