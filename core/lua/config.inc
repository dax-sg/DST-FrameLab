-- Resolve the settings once, in the owner scope, before any optional I/O.
local get = G.rawget(owner, "GetModConfigData")
local function option(name, default, min, max)
    if G.type(get) == "function" then
        local ok, value = G.pcall(get, name, ctx.is_client)
        if ok and G.type(value) == "number" and value >= (min or 0)
            and value <= (max or 1) and value % 1 == 0 then return value end
    end
    return default
end
local join = option("FastJoin", 1)
@OPTIONS@
-- Start asynchronous I/O before the host reads and compiles the main
-- controller. The optional export must never gate normal initialization.
if workshop_id and join == 1 and not compat.external then
    local ok, requested = G.pcall(function()
        local open = pkg.loadlib(dll, "luaopen_framelab_prewarm")
        if G.type(open) == "function" then return open(@PREWARM@) end
    end)
    if ok and requested == true then
        G.print("[FrameLabLoading] V8 workshop prewarm requested id="..workshop_id)
    end
end
local profile = option("FastProfile", 0)
compat.save_mode = option("LargeSaveMode", 1, 0, 2)
@RENDER@
local boot=G.rawget(G,key)
local injector=ctx.injector
if G.type(injector)=="table" then
    local ok,v=G.pcall(function()
        local get=injector.DS_LUAJIT_get_mod_version
        if G.type(get)=="function" then return get() end
    end)
    if ok and G.type(v)=="string" and v:match("^%d+%.%d+%.%d+") then boot.provider=v end
end
boot.stage="runtime"
local ok,start=G.pcall(ctx.import,"framelab_runtime.lua")
if not ok or G.type(start)~="function" then return skip("host-api","无法读取本端运行脚本") end
return start(pkg, dll, skip, join, @LOAD_ARGS@profile, compat)
