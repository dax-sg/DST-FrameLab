-- Lua entry for the external mod API of DontStarveLuaJIT2 3.7.x.
-- Opens only the module bundled with the enabled owner. No files are installed.
local ctx = ...
local G = GLOBAL
if G.type(ctx)~="table" then ctx=nil end
-- The stock mod entry can still explain a host/VM failure when no
-- native export is usable. Never publish a loader, path or raw error.
local key="FrameLabBoot_@ROLE@"
local owner_env=ctx and ctx.mod_env
local function publish(code)
    local old=G.rawget(G,key)
    if G.type(old)=="table" and code=="duplicate" then G.rawset(old,"duplicate",true) return end
    G.rawset(G,key,{stage=code,host=ctx and ctx.has_luajit==true and ctx.is_windows==true or false,
        folder=G.type(owner_env)=="table" and G.rawget(owner_env,"modname") or nil,version="@VERSION@"})
end
local function skip(code,why)
    if not why then why,code=code,"native-rejected" end
    publish(code)
    G.print("[FrameLab] 模组未启动，" .. G.tostring(why))
end
if not ctx or not ctx.has_luajit or not ctx.is_windows then return skip("host","需要 Windows x64 和 LuaJIT2") end
if ctx.is_client ~= @CLIENT@ then return end
if G.rawget(G,"WORLDGEN_MAIN") ~= nil then return end
if G.rawget(G,"FrameLabSnapshot") or G.rawget(G,"c_framelab") or (@CLIENT@ and G.rawget(G,"c_framelab_sample")) then return skip("duplicate","检测到已运行的 FrameLab，已跳过重复加载") end
publish("enter")
local owner = ctx.mod_env
local folder = G.type(owner) == "table" and G.rawget(owner, "modname")
if G.type(folder) ~= "string" or not folder:match("^[%w_%-]+$") then return skip("folder","请保留英文模组文件夹名") end
local root
local workshop_id = folder:match("^workshop%-(%d+)$")
if folder:lower():match("^workshop%-") then
    -- DST's MODROOT can be a virtual ../mods/workshop-* path. Only the
    -- host knows the active Steam library or the server's -ugc_directory.
    if not workshop_id or #workshop_id > 20 or workshop_id:sub(1,1)=="0" then
        return skip("workshop","无效的创意工坊编号")
    end
    local host = ctx.injector
    local resolved,getter = G.pcall(function() return host and host.DS_LUAJIT_get_workshop_dir end)
    if resolved and G.type(getter) == "function" then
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
if not root then return skip(workshop_id and "workshop" or "path","无法识别当前模组目录") end
local pkg = G.rawget(G,"package")
if G.type(pkg)~="table" or G.type(pkg.loadlib)~="function" then return skip("loadlib","当前 LuaJIT2 未提供 package.loadlib") end
local dll = root.."/@DLL@.dll"
if G.type(ctx.import) ~= "function" then return skip("host-api","前置缺少插件脚本加载接口") end
-- Inspect the active roster once. Merely subscribing to a package is inert.
-- In particular the StarveJIT and FastJoin workshop companions can be empty
-- installers, so only a live API or already loaded native module owns a hook.
local compat={tween=false, external=false}
local sj=G.rawget(G,"starvejit")
if G.type(sj)=="table" and G.rawget(sj,"version")~=nil then
    return skip("starvejit","StarveJIT 已运行，请只保留一套引擎优化并重启游戏")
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
