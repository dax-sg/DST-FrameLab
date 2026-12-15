name = "FrameLab · 世界模拟优化（房主）"
description = [[Windows 64 位房主或专服使用，需先启用 LuaJIT2。实测 DST 765779 和 DontStarveLuaJIT2 3.6.1。
加载本模组目录内的原生 DLL，优化空间查询、Lua 调用、物理和实体更新，限制集中补帧。修复重复标签漏查及等距目标的选择顺序。
1.4.3 按世界坐标判断移动与传送，避免同一帧内重复处理失效实体。
默认保留物理子步。持续过载时世界时间可能变慢。其他玩家不用安装。
按补丁特征码和接口判断兼容性，不再锁定文件哈希。
请勿与旧版 FrameLab 或 StarveJIT 同时启用。关闭或更换模组后完整重启游戏及本机专服。]]
author = "FrameLab"
version = "1.4.3"
api_version = 10
dst_compatible = true
client_only_mod = false
server_only_mod = true
all_clients_require_mod = false
configuration_options = {}
luajit_compatible = { dep_tailcall = false }
