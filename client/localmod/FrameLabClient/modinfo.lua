name = "FrameLab · 客户端优化"
description = [[Windows 64 位客户端，可选。先启用 DontStarveLuaJIT2。测试环境为 DST 765779 与 LuaJIT2 3.6.1。
1.5.3 加快着色器参数与动画矩阵处理。Vulkan 远景下，将适合的单个动画的多个图层按原顺序合并绘制，保留泛光、视距和物理设置。
默认覆盖 OB 高空视角。可单独关闭远景网格合并。效果因场景而异，其他后端保留原绘制路径。
改进移动、传送和实体移除的稳定性。保留空间查询、Lua 调用、编译缓存、动画合批及收包优化。
动画合批针对选定原版资源，可能有细微像素差异。编译缓存可能增加内存使用。
本地控制台执行 c_framelab() 可查看运行状态、内存和绘制计数。远程服务器需单独启用房主版。
按运行时特征码和接口判断兼容性。不要与本地 R1、R2 预览版、旧客户端或 StarveJIT 同时启用。更改设置后完整重启游戏。]]
author = "FrameLab"
version = "1.5.3"
api_version = 10
dst_compatible = true
client_only_mod = true
server_only_mod = false
all_clients_require_mod = false
configuration_options = {
    {
        name = "SceneryMesh",
        label = "远景网格合并",
        hover = "只读取镜头距离。仅限 Windows 64 位、LuaJIT2 的 Vulkan 后端和已测试的动画组合。修改后重启游戏。",
        options = {
            {description="超远景", data=1, hover="镜头距离达到 100 时尝试合并。普通镜头和 F9 首档保持原绘制。"},
            {description="含 OB 高空", data=2, hover="镜头距离达到 76 时尝试合并，包括 OB F9 首档。收益因环境而异。"},
            {description="关闭", data=0, hover="保留着色器参数与动画矩阵优化，按原顺序逐层绘制。"},
        },
        default = 2,
    },
    {
        name = "AnimationBatch",
        label = "动画合批",
        hover = "使用游戏内置绘制路径。改动后请完全退出并重启游戏。出现贴图异常可关闭。",
        options = {
            {description="已验证资源", data=1, hover="仅对通过检查的 11 份原版生物资源尝试合批。"},
            {description="仅蜘蛛", data=2, hover="仅普通蜘蛛、蜘蛛战士的原版外观。"},
            {description="关闭", data=0, hover="保留游戏原有的动画路径设置。"},
        },
        default = 1,
    },
}
luajit_compatible = { dep_tailcall = false }
