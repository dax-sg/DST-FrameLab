-- Run from client/. Treat boot diagnostics as part of the public contract.
local count=0
for _,client in ipairs({true,false}) do
    local path=(client and "localmod/FrameLabClient/" or "../server/localmod/FrameLab/").."plugin_main.lua"
    local key="FrameLabBoot_"..(client and "client" or "server")
    local function test(expected,mutate)
        local calls=0
        local g=setmetatable({CWD="C:/Game/data",print=function()end,
            package={loadlib=function() calls=calls+1 error("unexpected DLL read") end}}, {__index=_G})
        local ctx={has_luajit=true,is_windows=true,is_client=client,mod_env={modname="FrameLab"},
            import=function() error("missing reader") end}
        mutate(g,ctx)
        local env=setmetatable({GLOBAL=g},{__index=_G})
        setfenv(assert(loadfile(path)),env)(ctx)
        local state=rawget(g,key)
        assert((state and state.stage)==expected,tostring(expected).." failed")
        if expected=="host" then assert(state.host==false) end
        if expected=="ready" then assert(state.duplicate and state.provider=="retained") end
        assert(calls==0 and not rawget(g,"FrameLabMetricBatch"))
        count=count+1
    end
    test("host",function(g,c)c.has_luajit=false end)
    test("host",function(g,c)c.is_windows=false end)
    test(nil,function(g,c)c.is_client=not client end)
    test(nil,function(g,c)g.WORLDGEN_MAIN=true end)
    test("duplicate",function(g,c)g.FrameLabSnapshot=function()end end)
    test("ready",function(g,c)g.c_framelab=function()end g[key]={stage="ready",provider="retained"} end)
    test("folder",function(g,c)c.mod_env=nil end)
    test("folder",function(g,c)c.mod_env.modname="../Other" end)
    test("workshop",function(g,c)c.mod_env.modname="workshop-01" end)
    test("workshop",function(g,c)c.mod_env.modname="workshop-123" end)
    test("workshop",function(g,c)c.mod_env.modname="workshop-123"
        c.injector={DS_LUAJIT_get_workshop_dir=function()return "G:/mod/../x" end} end)
    test("path",function(g,c)g.CWD="data" end)
    test("loadlib",function(g,c)g.package={} end)
    test("host-api",function(g,c)c.import=nil end)
    test("starvejit",function(g,c)g.starvejit={version="test"} end)
end
print("P6 boot guards",count)
