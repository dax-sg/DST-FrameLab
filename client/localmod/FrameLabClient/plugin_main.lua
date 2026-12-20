-- Lua entry for the external mod API of DontStarveLuaJIT2 3.7.0.
-- Opens only the module bundled with the enabled owner. No files are installed.
local ctx = ...
local G = GLOBAL
-- The stock mod entry can still explain a host/VM failure when no
-- native export is usable. Never publish a loader, path or raw error.
local key="FrameLabBoot_client"
local owner_env=ctx and ctx.mod_env
local function publish(code)
    local old=G.rawget(G,key)
    if G.type(old)=="table" and code=="duplicate" then old.duplicate=true return end
    G.rawset(G,key,{stage=code,host=ctx and ctx.has_luajit==true or false,
        folder=G.type(owner_env)=="table" and G.rawget(owner_env,"modname") or nil,version="1.12.0"})
end
local function skip(code,why)
    if not why then why,code=code,"native-rejected" end
    publish(code)
    G.print("[FrameLab] 模组未启动，" .. G.tostring(why))
end
if not ctx or not ctx.has_luajit or not ctx.is_windows then return skip("starvejit","host-api","loadlib","path","workshop","folder","duplicate","host","需要 Windows x64 和 LuaJIT2") end
if ctx.is_client ~= true then return end
if G.rawget(G,"WORLDGEN_MAIN") ~= nil then return end
if G.rawget(G,"FrameLabSnapshot") or G.rawget(G,"c_framelab") or G.rawget(G,"c_framelab_sample") then return skip("检测到已运行的 FrameLab，已跳过重复加载") end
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
local dll = root.."/FrameLabClient.dll"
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
-- Resolve the native owner before staging any renderer. DST may provide the
-- complete roster before the other mod's Lua environment is constructed.
-- Reading metadata never executes code in another mod or changes its config.
local function language()
    local loc=G.rawget(G,"LOC")
    if loc and G.type(loc.GetLocaleCode)=="function" then
        local ok,v=G.pcall(loc.GetLocaleCode)
        if ok and G.type(v)=="string" and v~="" then return v end
    end
    local tr=G.rawget(G,"LanguageTranslator")
    local code=G.rawget(G,"locale") or (G.type(tr)=="table" and G.rawget(tr,"defaultlang"))
    if G.type(code)=="string" then return code end
    local info=G.rawget(owner,"modinfo")
    if G.type(info)=="table" and G.rawget(info,"name")=="FrameLab · 客户端优化" then return "zh" end
    return "en"
end
local lang=language()
compat.chinese=lang=="zh" or lang=="zhr" or lang=="zht"
local wild_id="autonoelle.render_batch"
local function manifest_id(id)
    -- Only candidate mods with a matching configuration key are inspected.
    -- Resolve a single, fixed file on the active host. Do not enumerate
    -- installed folders or read disabled subscriptions / arbitrary paths.
    local io,js=G.rawget(G,"io"),G.rawget(G,"json")
    if not io or G.type(io.open)~="function" or not js or G.type(js.decode)~="function" then return end
    local base
    local num=id:match("^workshop%-(%d+)$")
    if num and #num<=20 then
        local get=ctx.injector and ctx.injector.DS_LUAJIT_get_workshop_dir
        if G.type(get)=="function" then
            local dir=get()
            if G.type(dir)=="string" then base=dir:gsub("\\","/"):gsub("/+$","").."/"..num end
        end
    elseif id:match("^[%w_%-]+$") then
        local cwd=G.rawget(G,"CWD")
        local game=G.type(cwd)=="string" and cwd:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
        if game then base=game.."/mods/"..id end
    end
    if not base or not base:match("^%a:/") or base:find("//",1,true)
        or base:sub(3):find('[%c:*?"<>|]') or base:find("[%. ]/") then return end
    local file=io.open(base.."/plugin.json","rb")
    if not file then return end
    local ok,bytes=G.pcall(file.read,file,8193)
    file:close()
    if not ok or G.type(bytes)~="string" or #bytes>8192 then return end
    local spec=js.decode(bytes)
    if G.type(spec)=="table" then return G.rawget(spec,"id") end
end
local function render_peer(id,key,flat,title,info)
    local meta=G.type(info)=="table" and info or {}
    local explicit=G.rawget(meta,"plugin_id")
    local spec=G.rawget(meta,"plugin")
    if G.type(spec)=="table" then explicit=G.rawget(spec,"id") or explicit end
    local source
    if key=="workshop-3858124859" then source="workshop"
    elseif key==wild_id or explicit==wild_id then source="manifest"
    elseif flat=="dstrenderbatch" or flat=="plugindstbatch" or flat=="wildrender"
        or title=="野生渲染加速" or title=="wildrender·nativerenderbooster" then source="mod" end
    local options=G.rawget(meta,"configuration_options")
    local opt
    if G.type(options)=="table" then
        for _,v in G.pairs(options) do
            if G.type(v)=="table" and G.rawget(v,"name")=="EnableRenderBatch" then opt=v break end
        end
    end
    if not source and not opt then return end
    local enabled
    local get=G.rawget(G,"GetModConfigData")
    if G.type(get)=="function" then
        local ok,v=G.pcall(get,"EnableRenderBatch",id,true)
        if ok and G.type(v)=="boolean" then enabled=v end
    end
    if enabled==nil and opt then
        for _,field in G.ipairs({"saved_client","saved","default"}) do
            local v=G.rawget(opt,field)
            if G.type(v)=="boolean" then enabled=v break end
        end
    end
    if enabled==false then
        if source then compat.wild_disabled=true end
        return
    end
    if not source then
        local ok,v=G.pcall(manifest_id,id)
        if ok and v==wild_id then source="manifest" end
    end
    if source then
        compat.wild=true
        compat.wild_source=compat.wild_source or source
    end
end
local function active_mods()
    local manager,index=G.rawget(G,"ModManager"),G.rawget(G,"KnownModIndex")
    if G.type(manager)~="table" then manager={} end
    local checked={}
    -- 3833494568 registers its own cross-world connection handler in
    -- AddSimPostInit. Resolve this before the process-wide loader starts.
    local function migration_enabled(id,info,known)
        local getter=G.rawget(G,"GetModConfigData")
        if G.type(getter)=="function" then
            local ok,v=G.pcall(getter,"fast_migration",id,true)
            if ok and G.type(v)=="boolean" then return v end
        end
        local options=G.type(info)=="table" and G.rawget(info,"configuration_options")
        if G.type(options)=="table" then
            for _,opt in G.pairs(options) do
                if G.type(opt)=="table" and G.rawget(opt,"name")=="fast_migration" then
                    known=true
                    for _,k in G.ipairs({"saved_client","saved","default"}) do
                        local v=G.rawget(opt,k)
                        if G.type(v)=="boolean" then return v end
                    end
                end
            end
        end
        -- A known active peer whose config is unavailable can still
        -- register later. In 1.3.1 its migration switch defaults to on.
        if known then return true end
    end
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
        if not checked["render:"..key] then
            render_peer(id,key,flat,title,info)
            if compat.wild or G.type(info)=="table" and G.rawget(info,"configuration_options") then
                checked["render:"..key]=true
            end
        end
        local known_loader=key=="workshop-3833494568" or flat=="dstfastloading"
        if (known_loader or title=="快速加载") and not checked["migration:"..key] then
            local enabled=migration_enabled(id,info,known_loader)
            if enabled~=nil then
                checked["migration:"..key]=true
                compat.loading_peer=true
                if enabled then compat.peer_migration=true end
            end
        end
        if key=="workshop-3844633071" or flat=="dstanimationtween" or title=="dst动画补帧" or
           title=="dst动画补帧（768513本地适配）" then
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
    -- Some front-end loads expose KnownModIndex before manager.names.
    -- Do not treat a subscription as an enabled mod.
    local wild="workshop-3858124859"
    if index and not checked[wild] then
        local function is_set(method)
            local f=index[method]
            if G.type(f)=="function" then
                local ok,v=G.pcall(f,index,wild)
                return ok and v==true
            end
        end
        if (is_set("IsModEnabled") or is_set("IsModForceEnabled") or is_set("IsModTempEnabled"))
            and not is_set("IsModTempDisabled") then inspect(wild) end
    end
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
local jump = option("FastJump", 0)
if jump==1 and compat.peer_migration and not compat.external then
    jump=0
    compat.jump_deferred=true
    notice("检测到独立快速加载，跨世界跳转让给该模组。FrameLab 的内存预读设置保持不变。如需切换，请关闭对方的快速穿越世界并重启。")
end
local assets = option("FastAssets", 1)
local workers = option("FastWorkers", 2, 1, 8)
local memory = option("FastMemory", 256, 64, 512)
-- Start asynchronous I/O before the host reads and compiles the main
-- controller. The optional export must never gate normal initialization.
if workshop_id and join == 1 and not compat.external then
    local ok, requested = G.pcall(function()
        local open = pkg.loadlib(dll, "luaopen_framelab_prewarm")
        if G.type(open) == "function" then return open(workers, assets, memory) end
    end)
    if ok and requested == true then
        G.print("[FrameLabLoading] V7 workshop prewarm requested id="..workshop_id)
    end
end
local profile = option("FastProfile", 0)
compat.save_mode = option("LargeSaveMode", 1, 0, 2)
compat.r3 = option("R3Batch", 0)==1
compat.r3_mask = compat.r3 and option("R3Mask", 0)==1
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
return start(pkg, dll, skip, join, jump, assets, workers, memory, profile, compat)
