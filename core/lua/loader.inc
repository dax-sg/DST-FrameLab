-- Loaded by the LuaJIT2 package reader after the optional prewarm.
local ctx = ...
local G, owner = GLOBAL, ctx.mod_env
return function(pkg, dll, skip, join, @LOAD_ARGS@profile, compat)
compat=compat or {}
-- Resolve optional post-init slots in the mod environment, including a
-- strict environment with no slot. A rejected callback must stay inert even
-- if a foreign registrar queued it before failing. Do not wrap its body.
local function optional_postinit(get)
    local ok,register=G.pcall(get)
    if not ok or G.type(register)~="function" then return nil end
    return function(fn)
        local live=true
        local accepted,result=G.pcall(register,function(...)
            if live then return fn(...) end
        end)
        if not accepted or result==false then live=false return false end
        return result
    end
end
local AddSimPostInit=optional_postinit(function() return AddSimPostInit end)
local AddPlayerPostInit=ctx.is_client and optional_postinit(function() return AddPlayerPostInit end)
local function tr(ch,en)
    return compat.chinese and ch or en
end
local resolved,entry,reason=G.pcall(pkg.loadlib,dll,"luaopen_framelab_dst")
if not resolved then entry,reason=nil,"DLL unavailable" end
-- Resolve both exports on the same DLL. The loader may be absent in an old
-- package. A failed loader must leave the normal FrameLab entry usable.
local fast_jump = false@PACK_LOCAL@
local function start_loading()
    if compat.external then return "standalone-present" end
    local load = pkg.loadlib(dll, "luaopen_framelab_loading")
    if G.type(load) ~= "function" then return "unavailable" end
    local status, changed@PACK_RESULT@ = load(join, @LOADER@profile@PACK_ARG@)
@JUMP@
    if G.type(status) == "string" and status ~= "" then return status, changed end
    return "invalid status"
end
local loading_ok, loading_status, pending = G.pcall(start_loading)
if G.type(pending)~="string" then pending="" end
if not loading_ok then loading_status = "initialization failed" end
G.rawset(G,"FrameLabLoadingStatus",function() return loading_status end)
local function connect_loader()
    if G.type(loading_status)~="string" or not loading_status:find("join=1",1,true) then return end
    local dbg=G.rawget(G,"debug")
    local reg=dbg and dbg.getregistry and dbg.getregistry()
    local connect=reg and G.rawget(reg,"DSTFastCatalogConnectV5")
    local gate=ctx.game_lua_injector
    if G.type(connect)=="function" and G.type(gate)=="table" then
        local raw,kind=G.rawget,G.type
        connect(function(path)
            local moves=raw(gate,"relocations")
            local patches=raw(gate,"injectors")
            return kind(moves)=="table" and kind(patches)=="table"
                and not raw(moves,path) and not raw(patches,path)
        end)
    end
    local instance=G.rawget(G,"DSTFastLoading")
    if G.type(instance)=="table" and G.rawget(instance,"FrameLabOwner")=="framelab.windows.v6" and G.type(instance.Diagnostics)=="function" then
        G.rawset(G,"FrameLabLoadingDiagnostics",instance.Diagnostics)
    end
end
local connected=G.pcall(connect_loader)
if not connected then G.print("[FrameLabLoading] policy unavailable, using host scripts") end
G.print("[FrameLabLoading]", loading_status)
-- RAM-only save recovery owns only stock public callbacks. It also works
-- if a future executable or an old native module is refused.
if G.rawget(G,"ShardIndex") or G.rawget(G,"SaveIndex") then
    local ok=G.pcall(function()
        local install=ctx.import("framelab_world.lua")
        install(compat.save_mode or 1,ctx.is_client==true)
    end)
    if not ok then G.print("[FrameLabSave] reader unavailable, keeping stock callbacks") end
end
local function portable(why,category,code)
    G.rawset(G,"FrameLabCompatibility",function()
        local fn=G.rawget(G,"FrameLabSaveStatus")
        local ok,state
        if G.type(fn)=="function" then ok,state=G.pcall(fn) end
        return {version="@VERSION@",game_build=0,native=false,reason_code=category or "module",
            native_code=code,restart_required=pending~="",restart_options=pending,standalone=compat.external==true,duplicate=compat.duplicate==true,loading_peer=compat.loading_peer==true,jump_deferred=compat.jump_deferred==true,reason=G.tostring(why),loading=loading_status,
            save_state=ok and G.type(state)=="table" and state.state or "unavailable"}
    end)
    if category=="native-rejected" then return skip(why) end
    G.print("[FrameLabCompat] "..tr("原生入口未启用，保留可用的加载及存档路径。","Native inactive. Available loading and save paths remain enabled. ")..G.tostring(why))
end
if G.type(entry)~="function" then return portable(reason or "missing DLL export") end
local bound,q=G.pcall(entry,ctx.is_client,compat.tween==true,compat.external==true@NATIVE_ARGS@)
if not bound then return portable("Native initialization failed","native-rejected") end
if q==nil then
    if loading_status:find("layout=public-lua",1,true) then
        return portable(tr("游戏映像未匹配支持的版本或仅启用了公开加载路径，请核对游戏版本及模组更新。",
            "Game executable not recognized or public-only loading selected. Check game and mod versions."),"game-layout")
    elseif loading_status:match("layout=layout%-%d+") then
        return portable(tr("游戏版本已识别，请检查 LuaJIT2 接口及 VM 初始化。",
            "Game build recognized. Check LuaJIT2 services and VM initialization."),"vm")
    end
    return portable(tr("未取得原生状态，请核对游戏版本和前置。","No native status. Check game build and LuaJIT2."),"unresolved")
end
if G.type(q)~="function" then
    local reasons={
        [-1]="游戏映射范围不可读", [-5]="优化配置不兼容", [-8]="不支持当前多线程物理模式",
        [-9]="Lua 方法表布局不兼容", [-10]="物理步进特征码或虚表不匹配",
        [-14]="物理形状补丁点不匹配", [-17]="物理同步补丁点不匹配",
        [-19]="逻辑帧更新补丁点不匹配", [-26]="空间查询补丁点不匹配",
        [-28]="Lua 调用入口不匹配", [-29]="Lua 直调特征码不匹配",
        [-30]="脚本加载或解压入口不匹配", [-41]="着色器或动画上传入口不匹配",
        [-73]="服务端碰撞树调用点不匹配", [-18]="提交前补丁点发生变化或写入失败",
        [-37]="无法读取系统时钟", [-42]="缺少 Lua 事件接口", [-43]="注册 Lua 事件失败",
        [-44]="缺少 LuaJIT2 VM 接口", [-51]="已有其他 Lua 状态在使用本模组",
        [-54]="缺少 LuaJIT2 服务接口", [-55]="检测到重复的 FrameLab 插件",
        [-56]="缺少 Lua 事件订阅接口", [-57]="无法保留模组 DLL",
        [-58]="引擎初始化失败", [-59]="客户端与服务端模组不匹配", [-60]="绑定 Lua VM 失败",
    }
    local why = reasons[q] or (G.type(q)=="number" and "补丁特征码或安装条件不匹配" or "LuaJIT2 接口或 VM 布局不兼容")
    local code=G.type(q)=="number" and q or nil
    return portable(why..(code and "，代码 "..G.tostring(code) or ""),"native-rejected",code)
end
-- Native checks also cover the case where an unknown mod got there first.
-- DLL reload and mod upgrades need not coincide. Read the complete header
-- before exposing any metrics or installing a game-specific controller.
local function read_header()
    local function integer(key)
        local value=q(key)
        if value==nil then return 0 end
        if G.type(value)~="number" or value%1~=0 then G.error("invalid native status") end
        return value
    end
    local id=integer(932)
    return id,integer(936),id==@NATIVE@ and integer(1381) or 0,
        integer(937),integer(938),integer(939),integer(930)
end
local valid,build,game_build,revision,disabled_mask,retries,last_rejection,code=G.pcall(read_header)
if not valid then
    return portable(tr("原生状态接口不兼容，请重启游戏并核对模组版本。",
        "Incompatible native status interface. Restart the game and check mod versions."),"native-interface")
end
if revision<=0 then revision=0 end
-- Keep native calls private. Only the versioned read-only range is exposed.
if build==@NATIVE@ then
    if revision==@REV@ then
        G.rawset(G,"FrameLabMetricBatch",function() return q(1382) end)
        G.rawset(G,"FrameLabResourceBatch",function() return q(1386) end)
    end
    G.rawset(G,"FrameLabModuleMetric",function(key)
        if G.type(key)=="number" and key>=1300 and key<=1459 and key%1==0 then
            if (key>=1382 and key<=1384) or key==1386 then return -1 end
            if key==1385 and revision==@REV@ then return q(1) end
            return q(key)
        end
    end)
end
local function counters(last)
    if revision==@REV@ then
        local values=q(1383)
        if G.type(values)=="table" then return values end
    end
    local values={}
    for i=0,last do values[i]=q(i) end
    return values
end
if retries>0 then
    G.print("[FrameLabCompat] 原生功能已局部回退 / Partial fallback",disabled_mask,retries,last_rejection)
end
if G.type(code)~="number" or code<0 or code>@LIMIT@ then code=0 end
local function flagged(bit) return code%(bit*2)>=bit end
local function notice(message) G.print("[FrameLabCompat] "..message) end
if build and build>0 and (build~=@NATIVE@ or revision~=@REV@) then
    pending=pending=="" and "DLL" or pending..",DLL"
end
