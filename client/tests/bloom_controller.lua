-- Run the shipping Lua entry against a simulated HUD and a deterministic
-- wall clock. No Steam session, graphics context or native plugin required.
local base = "localmod/FrameLabClient/"
local checks = 0
local function check(v, why)
    checks = checks + 1
    assert(v, why)
end

local info = {}
setfenv(assert(loadfile(base.."modinfo.lua")), info)()
local opts = {}
for _, item in ipairs(info.configuration_options) do
    check(not opts[item.name], "unique option")
    opts[item.name] = item
end
check(info.version == "1.15.0" and info.client_only_mod and not info.all_clients_require_mod, "client")
check(opts.AnimationBatch.default == 1 and opts.SceneryMesh.default == 2, "existing defaults")
check(opts.HighViewBloom.default == 0 and #opts.HighViewBloom.options == 3, "opt in")
for i,option in ipairs(opts.HighViewBloom.options) do check(option.data == i-1, "mode id") end

local function object()
    local t={events={},valid=true}
    function t:IsValid() return self.valid end
    function t:ListenForEvent(e, fn)
        self.events[e] = self.events[e] or {}
        self.events[e][fn] = true
    end
    function t:RemoveEventCallback(e, fn) self.events[e][fn] = nil end
    function t:emit(e, data)
        local todo={}
        for fn in pairs(self.events[e] or {}) do todo[#todo+1]=fn end
        for _,fn in ipairs(todo) do fn(self,data) end
    end
    function t:DoPeriodicTask(_,fn)
        self.tick=fn
        return {Cancel=function() self.tick=nil end}
    end
    function t:StartWallUpdatingComponent(c)
        assert(not self.active, "duplicate update")
        self.active=c
    end
    function t:StopWallUpdatingComponent(c)
        assert(self.active==c, "wrong owner")
        self.active=nil
    end
    return t
end
local function player()
    local p=object()
    p.HUD={IsMapScreenOpen=function(hud) return hud.map end}
    return p
end

local function fixture(mode, flags)
    local a=flags or {}
    local m={clock=0,draws=0,reads=0,changes=0,wm=0,init={},mesh=0,native=0}
    local function q(k)
        if k==0 or k==16 or k==36 or k==48 then return k==48 and a.no_vm and 0 or 1 end
        if k==1 then m.wm=m.wm+1 return m.clock end
        if k==933 then return a.route or 0 end
        if k==934 then return a.r3 and 1 or 0 end
        if k==1381 then return 81704 end
        if k==932 then return 11500 end
        if k==930 then return a.tween and 1 or 0 end
        if k==953 then return a.r3 and 1 or 0 end
        if k==75 then m.reads=m.reads+1 return a.route==1 and 0 or m.draws end
        if k==935 then return a.route==1 and m.draws or 0 end
        if k==960 then return m.draws*32 end
        if k==740 or k==741 then m.mesh=0 elseif k==742 then m.mesh=1 end
        if k==743 then return m.mesh end
        if k==744 then return a.d3d and -2 or 1 end
        if k==745 then return m.mesh*1000 end
        if k==746 then return m.mesh*150000 end
        if k==749 then return 3 end
        return 0
    end
    local processor={pass=true,preference=true}
    function processor:IsBloomEnabled() return self.preference end
    function processor:EnablePostProcessEffect(id,value)
        assert(id==7 and type(value)=="boolean", "wrong effect")
        if self.throw and not value then error("missing effect") end
        self.pass=value
        m.changes=m.changes+1
    end
    function processor:SetBloomEnabled() error("preference write forbidden") end
    local function sink() end
    local g=setmetatable({TheCamera={distance=80},TheSim={GetTick=function() return 0 end},
        print=sink, PostProcessor=processor,PostProcessorEffects={Bloom=7},
        CWD="C:/Dst/data", package={loadlib=function(path,symbol)
            local root = a.workshop and "D:/content/3856217180/" or "C:/Dst/mods/FrameLabClient/"
            assert(path==root.."FrameLabClient.dll","path")
            if symbol=="luaopen_framelab_loading" then
                return function() m.loading=(m.loading or 0)+1 return "fixture" end
            end
            assert(symbol=="luaopen_framelab_dst")
            m.native=m.native+1
            return function()return q end
        end}},{__index=_G})
    g.TheFrontEnd={GetActiveScreen=function() return g.screen end}
    if a.foreign then g.c_framelab_ob=a.foreign end
    if a.worldgen then g.WORLDGEN_MAIN=true end
    local owner={modname=a.workshop and "workshop-3856217180" or "FrameLabClient"}
    if not a.absent then
        function owner.GetModConfigData(k,local_only)
            assert(local_only==true,"client config only")
            if k=="HighViewBloom" then
                if a.broken then error("config unavailable") end
                return mode
            end
            if k=="SceneryMesh" then return a.mesh or 2 end
            if k=="R3Batch" then return a.r3 and 1 or 0 end
            return 0
        end
    end
    local env=setmetatable({GLOBAL=g,print=sink},{__index=_G})
    if not a.no_sim then function env.AddSimPostInit(fn) m.init[#m.init+1]=fn end end
    function env.AddPlayerPostInit(fn) m.post=fn end
    function m:load()
        setfenv(dofile("tests/package_entry.lua")(base.."plugin_main.lua"),env)({
            has_luajit=true,is_windows=true,is_client=not a.server,mod_env=owner,
            injector={DS_LUAJIT_get_workshop_dir=function()return "D:/content" end}})
    end
    function m:activate(p)
        g.ThePlayer=p
        g.screen=p.HUD
        g.TheWorld:emit("playeractivated",p)
    end
    function m:join(master,late)
        local w=object()
        w.ismastersim=master
        g.TheWorld=w
        g.ThePlayer=nil
        local p=player()
        if not late then g.ThePlayer=p g.screen=p.HUD end
        for _,fn in ipairs(self.init) do fn() end
        if late then self:activate(p) end
        return w,p
    end
    function m:advance(ms,hz,draws)
        local dt=1000/(hz or 50)
        for _=1,math.floor(ms/dt+.5) do
            self.clock=self.clock+dt
            self.draws=self.draws+(draws or 2000)
            local w,p=g.TheWorld,g.ThePlayer
            if w and w.tick then w.tick() end
            local cmp=p and p.active
            if cmp then cmp:OnWallUpdate(dt/1000) end
        end
    end
    m.g,m.pp=g,processor
    m:load()
    if not a.no_join then m.w,m.p=m:join(a.master,a.late) end
    return m
end

for _,v in ipairs({0,false,3,-1,"1",{},1.5}) do
    local m=fixture(v)
    m:advance(6000)
    check(m.mesh==1 and m.pp.pass and m.changes==0, "R2 alone")
    check(m.g.c_framelab_ob==nil and not m.p.active and m.wm==0 and m.reads==0,"off has no sampler")
end
for _,a in ipairs({{absent=true},{broken=true},{no_vm=true},{no_sim=true},{server=true},{worldgen=true},{master=true}}) do
    local m=fixture(2,a)
    m:advance(5500)
    check(not m.p.active and m.changes==0,"unsupported context")
end
for _,case in ipairs({{route=0},{route=1,r3=true},{route=1,tween=true},{route=1,r3=true,tween=true}}) do
    local m=fixture(2,case)
    local src=case.route==0 and "DrawAnimFrame" or "AnimRender"
    m:advance(6000,60,300)
    check(m.changes==0 and m.g.c_framelab_ob().source==src,"no false trigger from layers")
    m:advance(6500,60,2100)
    local s=m.g.c_framelab_ob()
    check(s.held and s.anim_draws>=1800 and m.changes==1 and not m.pp.pass,"dense animated scene")
    if case.route==1 then check(m.reads==0,"never needs legacy hook") end
    m.g.TheCamera.distance=30
    m:advance(600,60,2100)
    check(not m.g.c_framelab_ob().held and m.changes==2 and m.pp.pass and m.pp.preference,"restore original bloom")
end
local off=fixture(2,{route=-1,tween=true})
off:advance(6000)
check(not off.p.active and off.changes==0,"no unsafe fallback when both counters are missing")
local missing=fixture(nil)
check(not missing.p.active and not missing.g.c_framelab_ob,"unset/upgrade")

for _,mesh in ipairs({0,1,2}) do
    for _,workshop in ipairs({true,false}) do
        for _,mode in ipairs({1,2}) do
            local m=fixture(mode,{mesh=mesh,workshop=workshop,late=workshop,d3d=mesh==1})
            local g=m.g
            local n=#m.init
            m:load()
            for _,fn in ipairs(m.init)do fn() end
            m:activate(m.p)
            check(#m.init==n and m.native==1 and m.loading==1, "entry idempotent")
            g.TheCamera.distance=30 m:advance(5000)
            check(m.mesh==0 and m.reads==0 and m.pp.pass and m.changes==0, "near")
            g.TheCamera.distance=80 m:advance(2600)
            check(m.pp.pass, "warmup and two full windows")
            check(m.mesh==(mesh==2 and 1 or 0), "R2 gate unchanged")
            m:advance(1000)
            local status=g.c_framelab_ob()
            check(status.held and status.mode==mode and status.threshold==(mode==1 and 55 or 90),"selected mode")
            check(m.pp.preference and not m.pp.pass and m.changes==1,"transient bypass")
            check(g.FrameLabSnapshot().bloom.held and g.TheCamera.distance==80,"diagnostics")
            m:advance(6000,100,1100)
            check(not m.pp.pass and m.changes==1,"no oscillation after recovery")
            m:advance(4500,100,600)
            check(m.pp.pass and m.changes==2,"sustained low load")
            g.TheCamera.distance=132 m:advance(4900)
            check(m.mesh==(mesh~=0 and 1 or 0) and not m.pp.pass,"ultra-wide")
            g.TheCamera.distance=80 m:advance(220)
            check(m.pp.pass and m.pp.preference,"substantial pull-in")
            m:advance(5000)
            check(not m.pp.pass,"new window")
            g.TheCamera.distance=60 m:advance(350)
            check(not m.pp.pass,"distance hysteresis")
            g.TheCamera.distance=55 m:advance(300)
            check(m.pp.pass and m.mesh==0,"normal distance")
            g.TheCamera.distance=80 m:advance(4800,80)
            check(m.pp.pass==(mode==1),"80 Hz distinguishes auto and high-refresh")
            g.c_framelab_ob(false)
            check(m.pp.pass and not g.c_framelab_ob().enabled,"manual pause")
            m:advance(4600)
            check(m.pp.pass,"manual pause sticks")
            g.c_framelab_ob(true)
            m:advance(4600)
            check(not m.pp.pass and g.c_framelab_ob(true).held,"manual resume idempotent")
            m.w:emit("onremove")
            check(m.pp.pass and not m.p.active and not g.c_framelab_ob().attached,"world exit")
            check(not next(m.p.events.playerdeactivated) and not next(m.p.events.onremove),"listeners removed")
        end
    end
end

local function suspended()
    local m=fixture(1)
    m:advance(4200)
    check(not m.pp.pass and m.pp.preference and m.changes==1,"setup")
    return m
end

for _,event in ipairs({"onremove","playerdeactivated","invalid","other","world"}) do
    local m=suspended()
    local g=m.g
    local old=m.p.active
    if event=="invalid" then
        m.p.valid=false
        m:advance(300)
    elseif event=="other" then
        m:activate(player())
    elseif event=="world" then
        local w,p=m:join(false,true)
        m.w:emit("onremove")
        check(w==g.TheWorld and p.active and g.c_framelab_ob().attached,"new world stays attached")
    else
        m.p:emit(event)
    end
    old:OnWallUpdate(.02)
    check(not m.p.active and m.pp.pass and m.changes==2,"restore at teardown")
    check(not next(m.p.events.onremove),"no player listeners after teardown")
end

for _,event in ipairs({"map","hud","frontend","popup","camera","distance","nan","infinite","lag","clock","counter"}) do
    local m=suspended()
    local g=m.g
    if event=="map" then m.p.HUD.map=true
    elseif event=="hud" then m.p.HUD=nil
    elseif event=="frontend" then g.TheFrontEnd=nil
    elseif event=="popup" then g.screen={}
    elseif event=="camera" then g.TheCamera=nil
    elseif event=="distance" then g.TheCamera.distance=nil
    elseif event=="nan" then g.TheCamera.distance=0/0
    elseif event=="infinite" then g.TheCamera.distance=math.huge
    elseif event=="lag" then m.clock=m.clock+2000
    elseif event=="clock" then m.clock=0
    elseif event=="counter" then m.draws=-1e9 end
    m:advance(800)
    check(m.pp.pass and m.changes==2,"reset on "..event)
    check(g.c_framelab_ob().enabled and not g.c_framelab_ob().held,"recoverable "..event)
end

do
    local m=fixture(2)
    m.pp.pass=false m.pp.preference=false
    m:advance(5200)
    check(m.reads==0 and m.changes==0 and not m.pp.pass,"preference off")
    m.pp.preference=true m.pp.pass=true
    m:advance(4900)
    check(m.changes==1 and not m.pp.pass,"resume after opt in")
    m.pp.preference=false
    m:advance(300)
    check(m.changes==1 and not m.pp.pass and not m.g.c_framelab_ob().held,"respect manual disable")
    m.g.TheCamera.distance=30 m:advance(3200)
    m.w:emit("onremove")
    check(not m.pp.pass and m.changes==1,"no resurrection")
end
for _,reason in ipairs({"pp","id","missing","player"}) do
    local m=suspended()
    if reason=="pp" then
        m.g.PostProcessor={IsBloomEnabled=function()return true end,
            EnablePostProcessEffect=function() m.changes=m.changes+1 end}
    elseif reason=="id" then m.g.PostProcessorEffects.Bloom=5
    elseif reason=="missing" then m.g.PostProcessorEffects=nil
    elseif reason=="player" then m.pp.preference=false end
    m:advance(450)
    m.w:emit("onremove")
    check(m.changes==1 and not m.g.c_framelab_ob().held,"release belongs to original pass only")
end

do
    local m=fixture(1)
    local g=m.g
    for i=1,12 do g.TheCamera.distance=i%2==0 and 76 or 90 m:advance(600) end
    check(m.reads==0 and m.changes==0,"camera moving")
    g.TheCamera.distance=64.99 m:advance(5000)
    check(m.reads==0 and m.changes==0,"below distance limit")
    g.TheCamera.distance=65 m:advance(5100,50,1799)
    check(m.reads>0 and m.changes==0,"below draw limit")
    m:advance(5100,100,3000)
    check(m.changes==0,"high rate")
    m:advance(2600,50,1800)
    check(m.changes==1,"at load limit")
    m:advance(4500,50,640)
    check(not m.pp.pass,"at low limit")
    m:advance(1750,50,600)
    m:advance(1250,50,850)
    m:advance(1750,50,600)
    check(not m.pp.pass,"only sustained light load restores")
    m:advance(2750,50,600)
    check(m.pp.pass and m.changes==2,"recovered after low load")
end

do
    local foreign=function()return "other" end
    local m=fixture(2,{foreign=foreign})
    m:advance(4800)
    check(m.g.c_framelab_ob==foreign and not m.pp.pass,"foreign console function")
    check(m.g.FrameLabSnapshot().bloom.held,"separate diagnostics")
    m.w:emit("onremove")
    check(m.pp.pass,"restore if name in use")
end
do
    local m=fixture(2)
    m.pp.throw=true
    m:advance(4400)
    local s=m.g.c_framelab_ob()
    check(m.pp.pass and not m.p.active and not s.enabled and not s.held,"API errors stop safely")
    check(m.mesh==1,"unrelated paths still run")
end

-- Test both sides of each update-rate boundary with no dependence on R2.
for _,mode in ipairs({1,2}) do
    local limit=mode==1 and 55 or 90
    local m=fixture(mode,{mesh=0})
    m:advance(6000,limit+1,2700)
    check(m.changes==0 and m.g.c_framelab_ob().wall_hz>limit,"fast enough")
    m:advance(4000,limit-1,2700)
    check(m.changes==1 and not m.pp.pass and m.mesh==0,"slow without mesh")
    m.g.TheCamera.distance=56
    m:advance(300)
    check(m.pp.pass and m.changes==2,"pull-in can recover before near cutoff")
    m.g.TheCamera.distance=70
    m:advance(4300,limit-1,2700)
    check(not m.pp.pass,"between bloom and R2 distance thresholds")
    m.g.TheCamera.distance=56
    m:advance(450,limit-1,2700)
    check(not m.pp.pass,"exact hold limit")
    m.g.TheCamera.distance=55.99
    m:advance(450,limit-1,2700)
    check(m.pp.pass,"below hold limit")
end

do
    local m=fixture(1)
    m:advance(3400,50,1000)
    m:advance(620,50,1800)
    m:advance(3600,50,1000)
    check(m.pp.pass and m.changes==0,"a single dense sample never suspends")
    m.g.PostProcessorEffects.Bloom=-1
    m:advance(4800)
    check(m.pp.pass and m.changes==0,"negative slot")
    m.g.PostProcessorEffects.Bloom=7
    m:advance(4800)
    check(not m.pp.pass,"graphics ready after join")
    m.g.TheWorld:emit("playeractivated",player())
    check(not m.pp.pass and m.p.active,"another player's activation ignored")
    m.g.ThePlayer=nil
    m.p.active:OnWallUpdate(.02)
    m.clock=m.clock+300
    if m.p.active then m.p.active:OnWallUpdate(.02) end
    check(m.pp.pass and not m.p.active,"local player lost")
end
do
    local m=fixture(0)
    local g=m.g
    g.c_framelab()
    local snapshot=g.FrameLabSnapshot()
    check(snapshot.high_view_bloom==0 and snapshot.bloom==nil,"explicit off diagnostics")
    m:advance(4800)
    g.c_framelab()
    check(m.changes==0 and not g.c_framelab_ob,"diagnostics never opt in")
end
do
    local m=suspended()
    local g=m.g
    local snap=g.FrameLabSnapshot()
    snap.bloom.held=false snap.bloom.enabled=false
    check(g.c_framelab_ob().held and g.c_framelab_ob().enabled,"snapshots are independent")
    g.c_framelab_ob("false")
    check(not m.pp.pass,"non-boolean control is read-only")
    g.c_framelab_ob(false)
    m.w:emit("onremove")
    check(m.changes==2 and m.pp.pass,"manual restore not repeated at teardown")
end

for _,fault in ipairs({"world","player","wall"}) do
    local m=fixture(1,{no_join=true,mesh=0})
    local w,p=object(),player()
    m.g.TheWorld,m.g.ThePlayer=w,p
    local target=fault=="world" and w or p
    local listen,start=target.ListenForEvent,p.StartWallUpdatingComponent
    local late
    function target:ListenForEvent(event,fn)
        listen(self,event,fn)
        if event=="onremove" and fault~="wall" then late=fn error("registration") end
    end
    if fault=="wall" then
        function p:StartWallUpdatingComponent(c) start(self,c) error("wall refused") end
    end
    for _,fn in ipairs(m.init) do check(pcall(fn),"bloom setup failure") end
    check(not p.active and not m.g.c_framelab_ob().attached,"no stale wall updates")
    target.ListenForEvent,p.StartWallUpdatingComponent=listen,start
    for _,fn in ipairs(m.init) do fn() end
    m:activate(p)
    if late then late() end
    check(p.active and m.g.c_framelab_ob().attached,"late listener ignored")
    w:emit("onremove")
    check(not p.active,"released retry")
end
print("Adaptive bloom checks",checks)
