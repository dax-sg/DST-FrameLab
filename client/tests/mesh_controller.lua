-- Exercise the actual Lua entry without a Steam session or game.
local n=0
local function expect(ok,label) n=n+1 assert(ok,label) end
local function exercise(opt,code,server,workshop,fault)
    local root=workshop and "D:/Test/322330/3856217180" or "C:/Test/mods/FrameLabClient"
    local ctx={enabled=0,reset=0,reads=0}
    local function q(k)
        if k==740 then ctx.enabled=0 ctx.reset=ctx.reset+1
        elseif k==741 then ctx.enabled=0
        elseif k==742 then ctx.enabled=1
        elseif k==743 then return ctx.enabled
        elseif k==0 or k==16 or k==36 or k==48 then return 1
        elseif k==749 then return code end
        return 0
    end
    local function sink() end
    local g=setmetatable({TheSim={GetTick=function() return 42 end},CWD="C:/Test/data",
        print=sink,package={loadlib=function(path,entry)
            if entry=="luaopen_framelab_prewarm" then return nil end
            if entry=="luaopen_framelab_loading" then
                expect(path==root.."/FrameLabClient.dll","same DLL")
                return function()return "fixture" end
            end
            expect(path==root.."/FrameLabClient.dll" and entry=="luaopen_framelab_dst","correct DLL")
            return function() return q end
        end},
        TheCamera={distance=30},ThePlayer={}},{__index=_G})
    local owner={modname=workshop and "workshop-3856217180" or "FrameLabClient",GetModConfigData=function(k,client)
        if k:match("^Fast") or k=="CpuSplit" then return nil end
        if k=="HighViewBloom" then return 0 end
        expect(k=="SceneryMesh" and client==true,"read client option")
        if opt==-1 then error("no config") end
        return opt
    end}
    local init,player,tick,remove
    local env=setmetatable({GLOBAL=g,print=sink,AddSimPostInit=function(fn)init=fn end,
            AddPlayerPostInit=function(fn)player=fn end},{__index=_G})
    local fn=dofile("tests/package_entry.lua")("localmod/FrameLabClient/plugin_main.lua")
    setfenv(fn,env)({has_luajit=true,is_windows=true,is_client=not server,mod_env=owner,
        injector=workshop and {DS_LUAJIT_get_workshop_dir=function() return "D:/Test/322330/" end} or nil})
    if server or (opt~=1 and opt~=2) or code~=3 then
        expect(not init and not player and ctx.enabled==0,"kept inactive")
        return
    end
    expect(type(init)=="function" and type(player)=="function","lifecycle")
    local w={ismastersim=true,ListenForEvent=function(_,e,cb)
        expect(e=="onremove","teardown event") remove=cb end,
        DoPeriodicTask=function(_,period,cb)
          expect(period==.25,"camera sampling")
          ctx.reads=ctx.reads+1 tick=cb return {Cancel=sink} end}
    g.TheWorld=w init()
    expect(tick==nil,"master skipped")
    w.ismastersim=false
    if fault then
        local listen,schedule=w.ListenForEvent,w.DoPeriodicTask
        local stale,late,disposed=nil,nil,0
        if fault=="listener" or fault=="declined_listener" then
            function w:ListenForEvent(_,fn)
                stale=fn
                if fault=="listener" then error("after enqueue") end
                return false
            end
        else
            function w:DoPeriodicTask(_,fn)
                late=fn
                fn() -- A provisional timer must not turn R2 on.
                if fault=="throw" then error("stale scheduler") end
                if fault=="removed" then
                    remove()
                    return {Cancel=function() disposed=disposed+1 end}
                end
                if fault=="false" then return false end
            end
        end
        g.TheCamera.distance=110
        expect(pcall(init) and not tick and ctx.enabled==0,"safe rejection "..fault)
        expect(disposed==(fault=="removed" and 1 or 0),"late handle")
        w.ListenForEvent,w.DoPeriodicTask=listen,schedule
        player() player()
        expect(ctx.reads==1 and tick and ctx.enabled==0,"retry after "..fault)
        if stale then stale() end
        if late then late() end
        expect(ctx.enabled==0,"late callback "..fault)
        tick()
        expect(ctx.enabled==1,"new timer after "..fault)
        return
    end
    init() player() player()
    expect(ctx.reads==1 and ctx.reset==2,"one watcher")
    for _,distance in ipairs({30,75.99,76,80,99.9,100,132,100,79,30}) do
        g.TheCamera.distance=distance
        tick()
        expect(ctx.enabled==(distance>=(opt==1 and 100 or 76) and 1 or 0),"camera gate")
        expect(g.TheCamera.distance==distance,"camera unchanged")
    end
    g.TheCamera.distance=132 g.ThePlayer=nil tick() expect(ctx.enabled==0,"missing player")
    g.ThePlayer={} tick() expect(ctx.enabled==1,"player ready")
    g.TheCamera=nil tick() expect(ctx.enabled==0,"no camera")
    g.TheCamera={distance=132} tick() remove()
    expect(ctx.enabled==0 and ctx.reset==3,"unload")
    local stale=tick
    init() stale()
    expect(ctx.enabled==0,"retired timer cannot poll a new activation of the same world")
    tick()
    expect(ctx.enabled==1 and ctx.reads==2 and ctx.reset==4,"reload")
end
for _,o in ipairs({-1,0,1,2,3}) do
    for _,workshop in ipairs({false,true}) do
        for code=0,3 do exercise(o,code,false,workshop) end
        exercise(o,3,true,workshop)
    end
end
for _,fault in ipairs({"listener","declined_listener","throw","nil","false","removed"}) do
    exercise(2,3,false,true,fault)
end
print("Mesh camera and lifecycle checks",n)
