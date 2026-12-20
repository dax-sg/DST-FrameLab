-- Lua entry for the external mod API of DontStarveLuaJIT2 3.7.0.
-- Opens only the module bundled with the enabled owner. No files are installed.
local ctx = ...
local G = GLOBAL
-- The stock mod entry can still explain a host/VM failure when no
-- native export is usable. Never publish a loader, path or raw error.
local key="FrameLabBoot_server"
local owner_env=ctx and ctx.mod_env
local function publish(code)
    local old=G.rawget(G,key)
    if G.type(old)=="table" and code=="duplicate" then old.duplicate=true return end
    G.rawset(G,key,{stage=code,host=ctx and ctx.has_luajit==true or false,
        folder=G.type(owner_env)=="table" and G.rawget(owner_env,"modname") or nil,version="1.10.0"})
end
local function skip(code,why)
    if not why then why,code=code,"native-rejected" end
    publish(code)
    G.print("[FrameLab] 模组未启动，" .. G.tostring(why))
end
if not ctx or not ctx.has_luajit or not ctx.is_windows then return skip("starvejit","host-api","loadlib","path","workshop","folder","duplicate","host","需要 Windows x64 和 LuaJIT2") end
if ctx.is_client ~= false then return end
if G.rawget(G,"WORLDGEN_MAIN") ~= nil then return end
if G.rawget(G,"FrameLabSnapshot") or G.rawget(G,"c_framelab") then return skip("检测到已运行的 FrameLab，已跳过重复加载") end
publish("enter")
local owner = ctx.mod_env
local folder = G.type(owner) == "table" and G.rawget(owner, "modname")
if G.type(folder) ~= "string" or not folder:match("^[%w_%-]+$") then return skip("请保留英文模组文件夹名") end
local root
local workshop_id = folder:match("^workshop%-(%d+)$")
if folder:lower():match("^workshop%-") then
    -- DST's MODROOT can be a virtual ../mods/workshop-* path. Only the
    -- host knows the active Steam library or the server's -ugc_directory.
    if not workshop_id or #workshop_id > 20 or workshop_id:sub(1,1)=="0" then
        return skip("无效的创意工坊编号")
    end
    local host = ctx.injector
    local getter = host and host.DS_LUAJIT_get_workshop_dir
    if G.type(getter) == "function" then
        local ok, path = G.pcall(getter)
        if ok and G.type(path) == "string" then
            path = path:gsub("\\","/"):gsub("/+$","")
            local tail = path:match("^%a:/(.+)$")
            if tail and not tail:find('[%c:*?"<>|]') and not path:find("//",1,true)
                and not (path.."/"):find("[%. ]/") then
                root = path.."/"..workshop_id
            end
        end
    end
else
    local cwd = G.rawget(G,"CWD")
    if G.type(cwd)=="string" then
        local game = cwd:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
        if game and game:match("^%a:/") then root = game.."/mods/"..folder end
    end
end
if not root then return skip("无法识别当前模组目录") end
local pkg = G.rawget(G,"package")
if not pkg or G.type(pkg.loadlib)~="function" then return skip("当前 LuaJIT2 未提供 package.loadlib") end
local dll = root.."/FrameLabWorld.dll"
if G.type(ctx.import) ~= "function" then return skip("前置缺少插件脚本加载接口") end
-- Inspect the active roster once. Merely subscribing to a package is inert.
-- In particular the StarveJIT and FastJoin workshop companions can be empty
-- installers, so only a live API or already loaded native module owns a hook.
local compat={tween=false, external=false}
local sj=G.rawget(G,"starvejit")
if G.type(sj)=="table" and G.rawget(sj,"version")~=nil then
    return skip("StarveJIT 已运行，请只保留一套引擎优化并重启游戏")
end
local loader,jumper=G.rawget(G,"DSTFastLoading"),G.rawget(G,"DSTFastJump")
-- The bundled early callback can create these APIs in the new world VM
-- before plugin_main is called again. Reattach its policy and jump callbacks.
local function external(api)
    return G.type(api)=="table" and G.type(G.rawget(api,"Status"))=="function"
        and G.rawget(api,"FrameLabOwner")~="framelab.windows.v6"
end
compat.external=external(loader) or external(jumper)
compat.tween=ctx.is_client and not not G.rawget(G,"DST_ANIMATION_TWEEN")
local function active_mods()
    local manager,index=G.rawget(G,"ModManager"),G.rawget(G,"KnownModIndex")
    if G.type(manager)~="table" then return end
    local checked={}
    local function inspect(id,info)
        if G.type(id)~="string" or id==folder then return end
        if not checked[id] and G.type(info)~="table" and index and G.type(index.GetModInfo)=="function" then
            local ok,found=G.pcall(index.GetModInfo,index,id)
            if ok then info=found end
        end
        checked[id]=true
        local name=G.type(info)=="table" and G.rawget(info,"name")
        local key=id:lower()
        local title=G.type(name)=="string" and name:lower():gsub("%s","") or ""
        local flat=key:gsub("[_%-%s]","")
        local owner_id=ctx.is_client and "workshop-3856217180" or "workshop-3856217184"
        local owner_name=ctx.is_client and "framelabclient" or "framelab"
        local role=ctx.is_client and "framelab·客户端优化" or "framelab·服务端优化"
        if key==owner_id or key==owner_name or title:find(role,1,true) then compat.duplicate=true end
        if key=="workshop-3853257361" or title=="starvejit" or flat=="starvejit" then compat.sj=true end
        if key=="workshop-3846243786" or title:find("快速进服与快速跳转",1,true) then compat.installer=true end
        if not ctx.is_client then return end
        if key=="workshop-3844633071" or flat=="dstanimationtween" or title=="dst动画补帧" then
            compat.tween=true
        end
        if flat:find("hypersmooth",1,true) or flat:find("240fps",1,true) or
           title:find("hypersmooth",1,true) or title:find("240fps",1,true) or title:find("240补帧",1,true) then
            compat.legacy=true
        end
    end
    local function scan(list)
        if G.type(list)~="table" then return end
        for k,item in G.pairs(list) do
            if G.type(item)=="string" then inspect(item)
            elseif G.type(item)=="table" then inspect(G.rawget(item,"modname"),G.rawget(item,"modinfo"))
            elseif item==true then inspect(k) end
        end
    end
    if G.type(manager.GetEnabledModNames)=="function" then
        local ok,items=G.pcall(manager.GetEnabledModNames,manager)
        if ok then scan(items) end
    end
    scan(G.rawget(manager,"enabledmods"))
    scan(G.rawget(manager,"modnames"))
    scan(G.rawget(manager,"mods"))
end
local roster_ok=G.pcall(active_mods)
local function notice(message) G.print("[FrameLabCompat] "..message) end
if not roster_ok then notice("无法完整读取启用列表，仍会校验原生入口") end
if compat.duplicate then notice("同一端有多份 FrameLab，只有先启动的一份生效，请关闭多余副本") end
if compat.sj then notice("已启用 StarveJIT 配套模组，请勿同时安装两套引擎优化") end
if compat.installer and not compat.external then notice("已启用快速进服安装包，独立 DLL 已加载时将让出加载入口") end
if compat.legacy then notice("发现 240FPS / HyperSmooth，请避免同时使用多套补帧工具") end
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
-- Start asynchronous I/O before the host reads and compiles the main
-- controller. The optional export must never gate normal initialization.
if workshop_id and join == 1 and not compat.external then
    local ok, requested = G.pcall(function()
        local open = pkg.loadlib(dll, "luaopen_framelab_prewarm")
        if G.type(open) == "function" then return open(2) end
    end)
    if ok and requested == true then
        G.print("[FrameLabLoading] V7 workshop prewarm requested id="..workshop_id)
    end
end
local profile = option("FastProfile", 0)
compat.save_mode = option("LargeSaveMode", 1, 0, 2)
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
local start = ctx.import("framelab_runtime.lua")
return start(pkg, dll, skip, join, profile, compat)
