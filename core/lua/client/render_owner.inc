local function restart_notice()
    if pending=="" then return end
    notice("更改尚未生效，请完整退出并重启游戏。Restart the game to apply changes. "..pending)
end
local guarded=flagged(64)
local function wild_loaded()
    return flagged(128) or (build==11500 and q(928)==1)
end
local resident=wild_loaded()
local wild=guarded or resident or compat.wild==true
local wild_source=compat.wild_source or (resident and "dll" or guarded and "startup" or "none")
-- A VM reset cannot swap a native renderer. Keep the startup decision
-- latched until a full process restart, without editing saved preferences.
local late=wild and not guarded
local wild_seen=build==11500 and q(929)==1
local changed_owner=late or (guarded and not compat.wild and
    (wild_seen or compat.wild_disabled==true or not resident))
if changed_owner then pending=pending=="" and "WildRender" or pending..",WildRender" end
local function render_notice()
    if not wild then return end
    if late then
        notice(tr("野生渲染加速在本次启动后才启用。已停止请求合批，请完全退出并重启以切换渲染入口。",
            "WildRender changed after startup. Batch requests paused. Quit and relaunch to switch renderers."))
    else
        notice(tr("已为野生渲染加速让出绘制。暂停 R1 着色器与动画矩阵、R2、R3、旧合批和泛光优化。其余优化按原配置运行。",
            "Rendering reserved for WildRender. R1 shader and matrix hooks, R2, R3, legacy batching and bloom are paused. Other settings are unchanged."))
    end
    if not wild_loaded() then
        notice(tr("检测到配置，但未见野生渲染加速 DLL。请核对前置和启用选项并完整重启。目前未确认合批生效。",
            "WildRender is configured but its DLL is not loaded. Check the host and enabled mods, then relaunch. Batching is unconfirmed."))
    end
    if guarded then
        notice(tr("实体创建和需游戏分配内存的查询沿用原版路径。内存预读和常规空间查询独立运行。",
            "The game handles entity creation and queries that need the game allocator. RAM prefetch and regular spatial queries remain independent."))
    end
    G.print("[FrameLabCompat] WildRender source="..wild_source.." dll="..G.tostring(wild_loaded())
        .." render_deferred="..G.tostring(guarded).." loading="..loading_status)
end
render_notice()
local tween=compat.tween or flagged(1)
local standalone=compat.external or flagged(32) or loading_status=="standalone-present"
if tween then notice(tr("检测到 DST动画补帧，已保留其绘制入口。运行状态可用 c_framelab() 查看。",
    "Animation Tween detected. Its draw path is reserved. Use c_framelab() to check runtime status.")) end
-- The mod may be listed even if it declined this game version. Resolve its
-- public API at query time. Do not poll GetStats (it can print or run Lua)
-- from snapshots, rendering, world reset or the simulation loop.
local function tween_reader()
    local api=G.rawget(G,"DST_ANIMATION_TWEEN")
    local fn=G.type(api)=="table" and G.rawget(api,"GetStats")
    if G.type(fn)=="function" then return fn end
end
local function read_tween()
    local fn=tween_reader()
    if not fn then return tween and "no-api" or "not-detected" end
    local ok,s=G.pcall(fn)
    if not ok or G.type(s)~="table" then return "unavailable" end
    local installed,enabled=G.rawget(s,"installed"),G.rawget(s,"enabled")
    if installed==false then return "not-installed" end
    if installed~=true or G.type(enabled)~="boolean" then return "unavailable" end
    return enabled and "active" or "disabled",s
end
local function tween_status()
    local status=read_tween()
    return status
end
G.rawset(G,"FrameLabTweenStatus",tween_status)
if flagged(2) then notice("动画绘制入口不可用，已让出绘制、R2 和动画批处理") end
if flagged(4) then notice("着色器入口不可用，已跳过着色器缓存及相关绘制优化") end
if flagged(8) then notice("泛光绘制入口不可用，已跳过泛光剔除") end
if flagged(16) then notice("游戏目录中已加载额外代理 DLL，请核对旧补帧、StarveJIT 或独立加速器的安装情况，未修改文件") end
if standalone then notice("独立快速进服或快速跳转正在运行，内置加载器已让出入口") end
