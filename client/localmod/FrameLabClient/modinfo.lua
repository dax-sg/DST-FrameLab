name = "FrameLab · 客户端优化"
description = [[Windows 64 位客户端，可选。实测 DST 765779 和 DontStarveLuaJIT2 3.6.1，需先启用 LuaJIT2。
从本模组目录加载原生 DLL，优化本地空间查询、Lua 调用、编译缓存、动画绘制与收包。修复重复标签引起的漏查。
动画合批只处理指定的原版资源，可能有细微像素差异，可在设置里关闭。编译缓存可能增加内存使用。
执行 c_framelab() 可查看本进程内存。可选的省内存启动参数见 NOTICE.txt，单独启用模组不会切换分配器。
无法改变远程服务器的物理和补帧。房主需要在世界模组中另行启用 FrameLab 房主版。
按补丁特征码和接口判断兼容性，不再锁定文件哈希。
请勿与旧版 FrameLab 或 StarveJIT 同时使用。关闭或更换模组后请完整重启游戏。]]
author = "FrameLab"
version = "1.5.2"
api_version = 10
dst_compatible = true
client_only_mod = true
server_only_mod = false
all_clients_require_mod = false
configuration_options = {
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
