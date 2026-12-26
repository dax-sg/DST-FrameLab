-- Run from client/ with LuaJIT. Simulates the public mod package reader only.
-- No Steam installation or game binaries needed.
local count=0
local function check(ok,why)
    count=count+1
    assert(ok,why)
end
for _,client in ipairs({true,false}) do
    local root=client and "localmod/FrameLabClient/" or "../server/localmod/FrameLab/"
    local id=client and "3856217180" or "3856217184"
    local filename=client and "FrameLabClient.dll" or "FrameLabWorld.dll"
    local expected="H:/Steam Library/custom_ugc/content/322330/"..id.."/"..filename
    local function trial(mode,invalid)
        local order,opened,events,reads={},{},{},{}
        local function mark(n) order[#order+1]=n end
        local g=setmetatable({CWD="C:/other/data",print=function(a) events[#events+1]=a end},{__index=_G})
        local env=setmetatable({GLOBAL=g,modname="workshop-"..id,AddSimPostInit=function()end},{__index=_G})
        local ctx={mod_env=env,has_luajit=true,is_windows=true,is_client=client,injector={}}
        local cfg={FastJoin=1,FastAssets=1,FastWorkers=4,FastMemory=128,FastJump=0,FastProfile=0}
        if mode=="off" then cfg.FastJoin=0 end
        if mode=="scripts" then cfg.FastAssets=0 end
        if mode=="defaults" then cfg={FastWorkers=99,FastMemory=-2,FastAssets="true"} end
        if mode=="role" then ctx.is_client=not client end
        if mode=="worldgen" then g.WORLDGEN_MAIN=true end
        if mode=="nojit" then ctx.has_luajit=false end
        if mode=="nowin" then ctx.is_windows=false end
        if mode=="already" then g.FrameLabSnapshot=function() end end
        if mode=="id" then env.modname=invalid end
        function env.GetModConfigData(k,scope)
            reads[#reads+1]={k,scope}
            return cfg[k]
        end
        function ctx.injector.DS_LUAJIT_get_workshop_dir()
            mark("root")
            if mode=="throwroot" then error("bad host") end
            if mode=="path" then return invalid end
            return "H:\\Steam Library\\custom_ugc\\content\\322330\\"
        end
        if mode=="missingroot" then ctx.injector=nil end
        if mode=="badhost" then ctx.injector=true end
        if mode=="strictroot" then ctx.injector=setmetatable({},{__index=function()error("host not ready")end}) end
        local preload,loadargs
        g.package={loadlib=function(path,symbol)
            opened[#opened+1]=path
            if symbol=="luaopen_framelab_prewarm" then
                mark("pre")
                if mode=="throwresolve" then error("missing") end
                if mode=="absent" then return nil end
                return function(...)
                    preload={...}
                    if mode=="throwpre" then error("refused") end
                    return mode~="refuse"
                end
            end
            if symbol=="luaopen_framelab_dst" then
                mark("resolve")
                return function(c) mark("core") return -59 end
            end
            if symbol=="luaopen_framelab_loading" then
                return function(...) mark("load") loadargs={...} return "mock" end
            end
            error("unrecognized entry")
        end}
        function ctx.import(n)
            mark(n)
            return setfenv(assert(loadfile(root..n)),env)(ctx)
        end
        setfenv(assert(loadfile(root.."modmain.lua")),env)()
        check(#opened==0,"No local fallback for Workshop IDs")
        ctx.import("plugin_main.lua")
        if mode=="id" or mode=="role" or mode=="worldgen" or mode=="nojit" or mode=="nowin" or mode=="already"
            or mode=="path" or mode=="missingroot" or mode=="badhost" or mode=="strictroot" or mode=="throwroot" then
            check(#opened==0 and not loadargs,"unexpected native entry: "..mode)
            return
        end
        local enabled=mode~="off"
        check(table.concat(order,",")=="plugin_main.lua,root,"..(enabled and "pre," or "")..
            "framelab_runtime.lua,resolve,load,core","order "..mode)
        for _,p in ipairs(opened) do check(p==expected,"wrong DLL "..p) end
        local seen={}
        for _,r in ipairs(reads) do
            check(r[2]==client and not seen[r[1]],"option scope / duplicate "..r[1])
            seen[r[1]]=true
        end
        local defaults=mode=="defaults"
        local assets=mode=="scripts" and 0 or 1
        local workers,mb=defaults and 2 or 4,defaults and 256 or 128
        local args=client and {enabled and 1 or 0,0,assets,workers,mb,0} or {enabled and 1 or 0,0,0,0,0,0,1}
        check(table.concat(loadargs,",")==table.concat(args,","),"main configuration")
        if preload then
            local warm=client and {workers,assets,mb} or {2}
            check(table.concat(preload,",")==table.concat(warm,","),"prewarm configuration")
        end
        local ok=preload~=nil and mode~="throwpre" and mode~="refuse"
        local logged=table.concat(events,"\n"):find("workshop prewarm requested id="..id,1,true)~=nil
        check(logged==ok,"false prewarm confirmation")
    end
    for _,mode in ipairs({"active","off","scripts","defaults","absent","throwresolve","throwpre","refuse",
        "role","worldgen","nojit","nowin","already","missingroot","badhost","strictroot","throwroot"}) do trial(mode) end
    for _,bad in ipairs({"workshop-0","workshop-01","workshop-bad","workshop-1234-x","workshop-1/../2",
                          "Workshop-aaa","workshop-123456789012345678901"}) do trial("id",bad) end
    for _,bad in ipairs({"","../mods","C:/data/../mods","D:relative","C:/./x","//server/share","C:/x:bad",
                          "C:/x//y","C:/x\0y","C:/.. /path",123}) do trial("path",bad) end
end
print("Workshop prewarm checks",count)
