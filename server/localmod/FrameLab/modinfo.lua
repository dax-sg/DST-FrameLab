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

name = languages("FrameLab · 服务端优化（房主 / 专服）", "FrameLab Server")
description = languages(
[[Windows 64 位房主与专服 · 1.12.0
请先启用 DontStarveLuaJIT2。
适配 DST 768999 / 前置 3.7.1。
加入房间的其他玩家无需安装。

地面和洞穴分别在内存中预读脚本。
大型世界和实体表超限时自动尝试恢复。
优化碰撞筛选、空间查询、实体更新、
生物寻敌、行为树和网络同步。
平摊短时卡顿，持续过载时有限追赶。
保留原版物理子步与 AI 顺序。可选分核。

勿与 StarveJIT 或独立加载器叠加。
更新或改加载配置后重启各分片。
分片状态 c_framelab_health()。]],
[[Windows x64 | Server 1.12.0
Enable DontStarveLuaJIT2 first.
DST 768999 and LuaJIT2 3.7.1.
Guests need no extra mod.

Each shard loads scripts in RAM.
Large world and entity recovery.
Speeds up collisions, queries,
AI searches and network sync.
Smooths spikes and bounds catch-up.
Keeps stock physics substeps,
AI timing and decision order.

Avoid StarveJIT and other loaders.
Restart each shard after changes.
Check with c_framelab_health().]])
author = "大雄(山哥)"
version = "1.12.0"
api_version = 10
icon_atlas = "modicon.xml"
icon = "modicon.tex"
dst_compatible = true
client_only_mod = false
server_only_mod = true
all_clients_require_mod = false
configuration_options = {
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
        label = languages("快速加载", "Fast loading"),
        hover = languages("在内存中预读脚本和翻译，加快文件查找。修改后重启相应的地面或洞穴分片。", "Cache scripts, translations and paths in RAM. Restart the affected shards."),
        options = toggle(),
        default = 1,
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
        hover = languages("诊断用。请设置 LOADPROF_OUT 输出目录，修改后重启对应分片。", "Set LOADPROF_OUT to a log folder for diagnostics. Restart the affected shards."),
        options = toggle(),
        default = 0,
    },
}
luajit_compatible = { dep_tailcall = false }
