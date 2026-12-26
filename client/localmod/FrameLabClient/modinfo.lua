-- DST supplies locale in the modinfo environment. Only display text is localized.
local function languages(ch, en)
    return (locale == "zh" or locale == "zhr" or locale == "zht" or locale == "chs" or locale == "cht"
        or locale == "zh-cn" or locale == "zh-tw" or locale == "zh_CN" or locale == "zh_TW"
        or locale == "zh_cn" or locale == "zh_tw" or locale == "zh-CN" or locale == "zh-TW"
        or locale == "schinese" or locale == "tchinese" or locale == "chinese") and ch or en
end

local function toggle()
    return {
        {description = languages("关闭", "Off"), data = 0},
        {description = languages("开启", "On"), data = 1},
    }
end

name = languages("FrameLab · 客户端优化", "FrameLab Client")
description = languages(
[[Windows 64 位客户端 · 1.15.0
请先启用 DontStarveLuaJIT2。
适配 DST 768999 / 前置 3.7.1。

默认开启纯内存快速进服和资源预取。
大型地图超限时自动尝试内存恢复。
下洞与回地面的快速跳转可单独开启。
优化远景绘制、空间查询和进场收包。
R3 默认关闭，支持 ANGLE GLES2/3。
可搭配工坊 DST动画补帧 0.1.14。
R3 或补帧会暂停 R2 和旧合批。
启用野生渲染加速时自动让出绘制。
关闭对方并重启后恢复原有设置。
高空泛光调节和同机 CPU 分核可选。

勿与 StarveJIT 或独立加载器叠加。
改 R3 和加载配置后请退出游戏再启动。
在主菜单或暂停菜单查看运行状态。]],
[[Windows x64 | Client 1.15.0
Enable DontStarveLuaJIT2 first.
DST 768999 and LuaJIT2 3.7.1.

Fast joins and prefetch use RAM.
Large map recovery in RAM.
Optional fast cave transfers.
Optimizes queries and drawing.
R3 defaults off. ANGLE GLES2/3.
Supports Workshop Tween 0.1.14.
R3 or Tween pauses R2 and
legacy animation batching.
WildRender takes over rendering.
Disable it and restart to restore
your FrameLab render settings.

Avoid StarveJIT and other loaders.
Quit and relaunch for R3 or
loading settings to take effect.
Status on main and pause menus.]])
author = "大雄(山哥)"
version = "1.15.0"
api_version = 10
icon_atlas = "modicon.xml"
icon = "modicon.tex"
dst_compatible = true
client_only_mod = true
server_only_mod = false
all_clients_require_mod = false
configuration_options = {
    {
        name = "SceneryMesh",
        label = languages("远景网格合并", "Distant meshes (R2)"),
        hover = languages("Vulkan 远景下按原顺序合并同一动画的图层。无需 OB，修改后重启。", "Vulkan only. Merge distant layers in draw order. OB is optional. Restart to apply."),
        options = {
            {description = languages("超远景", "Very far"), data = 1, hover = languages("镜头距离达到 100 后尝试合并。", "Starts at camera distance 100.")},
            {description = languages("含 OB 高空", "Include OB view"), data = 2, hover = languages("从距离 76 开始，包括 OB 的 F9 首档。", "Distance 76, including the first OB F9 view.")},
            {description = languages("关闭", "Off"), data = 0, hover = languages("保留 R1 着色器和动画矩阵优化。", "Keep R1 shader and matrix optimizations.")},
        },
        default = 2,
    },
    {
        name = "AnimationBatch",
        label = languages("动画合批", "Legacy batching"),
        hover = languages("用游戏内置绘制方式优化部分原版生物。贴图异常时请关闭并重启。", "Use built-in batching for stock creatures. If textures look wrong, turn off and restart."),
        options = {
            {description = languages("已验证资源", "Verified builds"), data = 1, hover = languages("仅尝试 11 份通过检查的原版外观。", "Checks 11 original creature builds.")},
            {description = languages("仅蜘蛛", "Spiders only"), data = 2, hover = languages("仅限普通蜘蛛和蜘蛛战士的原版外观。", "Stock spiders and spider warriors only.")},
            {description = languages("关闭", "Off"), data = 0, hover = languages("使用游戏原有动画绘制设置。", "Use the game's animation settings.")},
        },
        default = 1,
    },
    {
        name = "HighViewBloom",
        label = languages("高空自适应泛光", "Adaptive bloom"),
        hover = languages("高空动画密集、负载持续过高时暂时关闭光晕，拉近后恢复。保留游戏偏好。", "Pause glow under load when zoomed out. Zoom in to restore your usual setting."),
        options = {
            {description = languages("关闭", "Off"), data = 0, hover = languages("不调整游戏泛光。", "Leave bloom unchanged.")},
            {description = languages("自动", "Auto"), data = 1, hover = languages("画面更新率持续低于每秒 55 次时暂停。", "Pause below 55 sustained screen updates/s.")},
            {description = languages("高刷优先", "High refresh"), data = 2, hover = languages("画面更新率持续低于每秒 90 次时暂停。", "Pause below 90 sustained screen updates/s.")},
        },
        default = 0,
    },
    {
        name = "CpuSplit",
        label = languages("CPU 分核", "CPU split"),
        hover = languages("同机开服并游玩时，双端都选「同机自动」并重启，进入同一世界后配对。", "On one PC, set both mods to Auto. Restart both and join the same world."),
        options = {
            {description = languages("关闭", "Off"), data = 0, hover = languages("保留 Windows 原有的 CPU 调度。", "Keep the current Windows CPU settings.")},
            {description = languages("同机自动", "Auto (same PC)"), data = 1, hover = languages("核心足够时，客户端与服务端分用不同物理核心。", "Use separate physical cores when available.")},
        },
        default = 0,
    },
    {
        name = "FastJoin",
        label = languages("快速进服", "Fast joining"),
        hover = languages("在内存中预读脚本和翻译，按模组组合学习访问顺序。修改后重启游戏。", "Preload scripts and translations in RAM. Restart the game after changes."),
        options = toggle(),
        default = 1,
    },
    {
        name = "FastJump",
        label = languages("快速跳转", "Fast cave transfers"),
        hover = languages("下洞和回地面时尝试复用 Lua 环境。修改后请完全退出游戏再启动。", "Reuse Lua on cave trips. Quit and relaunch the game after changes."),
        options = toggle(),
        default = 0,
    },
    {
        name = "FastAssets",
        label = languages("资源预取", "Asset prefetch"),
        hover = languages("配合快速进服，在内存中预取纹理、动画和着色器。修改后重启游戏。", "Prefetch textures, animations and shaders in RAM. Restart the game to apply."),
        options = toggle(),
        default = 1,
    },
    {
        name = "FastWorkers",
        label = languages("预取线程数", "Prefetch workers"),
        hover = languages("脚本、动画和模组预读共用的线程上限。同机建议 2 个。修改后重启游戏。", "Shared prefetch limit. Try 2 when hosting. Restart the game to apply."),
        options = {
            {description = languages("1 个", "1 worker"), data = 1},
            {description = languages("2 个", "2 workers"), data = 2},
            {description = languages("3 个", "3 workers"), data = 3},
            {description = languages("4 个", "4 workers"), data = 4},
            {description = languages("5 个", "5 workers"), data = 5},
            {description = languages("6 个", "6 workers"), data = 6},
            {description = languages("7 个", "7 workers"), data = 7},
            {description = languages("8 个", "8 workers"), data = 8},
        },
        default = 2,
    },
    {
        name = "FastMemory",
        label = languages("预取内存上限", "Prefetch memory"),
        hover = languages("只限制动画预取缓冲，内存不足时自动下调。修改后重启游戏。", "Limits animation buffers only. Reduced when RAM is low. Restart to apply."),
        options = {
            {description = "64 MiB", data = 64},
            {description = "128 MiB", data = 128},
            {description = "256 MiB", data = 256},
            {description = "384 MiB", data = 384},
            {description = "512 MiB", data = 512},
        },
        default = 256,
    },
    {
        name = "LargeSaveMode",
        label = languages("大型存档兼容", "Large save support"),
        hover = languages("仅在世界数据编译时常量超限才尝试纯内存恢复。不会改写存档。控制台用 c_framelab_save() 查看。重启后生效。", "Retry a world in RAM only on a constant limit. Never rewrites saves. Restart to apply. Check c_framelab_save()."),
        options = {
            {description = languages("关闭", "Off"), data = 0},
            {description = languages("自动恢复", "Automatic"), data = 1},
            {description = languages("恢复并记录详情", "Auto + details"), data = 2, hover = languages("额外记录每次世界解析的耗时、字节数和结果，不记录存档内容。", "Also log parse times, byte counts and results without save contents.")},
        },
        default = 1,
    },
    {
        name = "FastProfile",
        label = languages("加载性能记录", "Loading profiler"),
        hover = languages("诊断用。请设置 LOADPROF_OUT 输出目录，修改后重启游戏。", "Set LOADPROF_OUT to a log folder for diagnostics. Restart the game to apply."),
        options = toggle(),
        default = 0,
    },
    {
        name = "R3Batch",
        label = languages("R3 动态合批", "R3 dynamic batching"),
        hover = languages("跨实体合并动画图层，可配合补帧。暂停 R2 和旧合批。启用野生渲染加速后自动让出绘制，切换后重启。", "D3D11 or Vulkan. Pauses R2 and legacy batching. Defers to WildRender. Restart after changes."),
        options = {
            {description = languages("关闭", "Off"), data = 0, hover = languages("保留原来的远景和动画合批设置。", "Keep your distant mesh and legacy settings.")},
            {description = languages("开启", "On"), data = 1, hover = languages("无需补帧模组。光影异常时请关闭并重启。", "If visuals break, disable and restart.")},
        },
        default = 0,
    },
    {
        name = "R3Mask",
        label = languages("R3 半透明与模板优化（实验）", "R3 blending and stencil (experimental)"),
        hover = languages("仅在 R3 开启时生效。保留半透明层次和模板写入，减少无效绘制。修改后请重启。", "Requires R3. Preserves blend order and stencil writes. Restart to apply."),
        options = toggle(),
        default = 0,
    },
    {
        name = "StatusPanel",
        label = languages("FrameLab 状态入口", "FrameLab status button"),
        hover = languages("在主菜单和暂停菜单查看运行状态、冲突、内存、R3 提交帧率和恢复次数。关闭后仍可输入 c_framelab_panel()。", "View status, conflicts, RAM use, R3 present FPS and recovery counts on the main and pause menus. c_framelab_panel() still works when hidden."),
        options = toggle(),
        default = 1,
    },
}
luajit_compatible = { dep_tailcall = false }
