# 独立离线复核

以下文件仅用于独立的临时测试世界。运行包不会安装或加载测试脚本。目录中没有游戏、工坊文件、私人存档、本机启动工具和计时器二进制文件。

## 1.4.2 兼容性测试

先运行对应工程的 `test.ps1`，确认 `Compatibility regression` 完成。实机测试时请使用单独的测试世界，先只开普通版 LuaJIT2，再启用本版。查日志确认 `state=1`、`sites=107`、`v=1.4.2 mod=1`。对照游戏附带和独立专服安装中的程序，分别启动地面分片并采样。下列查询用例在本版重跑。

## 1.4.1 空间查询回归

在独立测试模组中依次运行 [duplicate.lua](duplicate.lua) 与 [ties.lua](ties.lua)。两者是共用同一作用域的测试片段，不能单独充当普通模组。前一个片段同步完成，后一个通过 TEST.After 调度，最后才调用 TEST.Done()。

把两段按顺序拼接，替换 [replay_fixture.lua](replay_fixture.lua) 的占位注释 `--[[CASE]]`，将生成的文件用作一次性服务端测试模组的 modmain.lua。在离线新进程中等到 [FLREPLAY] DONE。

16 种条件要同时核对普通查询、带元表查询、注册查询及预期命中对象。100 组距离分布要核对所有位置以及 FindEntity 实际选中的实体，不能只比较数量。要求全部断言通过，出现 16 条 [QDUP]、100 条 [QEDGE] 和 100 条 [QPICK]。与原版比较时按创建编号核对，不跨进程比较 GUID。原生层的匹配矩阵由本端 test.ps1 自动运行。

## 1.4.0 行为树回退

[status140.lua](status140.lua) 仅使用自建的三节点树。在普通版 LuaJIT2 的隔离服务端、原版行为树类及 FrameLab 默认配置下，将片段放进单独的测试模组，在它前面同一作用域定义 `local G=GLOBAL`。等模拟初始化完成、日志显示 `BehaviourStatus=1` 后，在同一世界环境执行 `G.MyLabReport(0)`。只在临时测试中使用这一全局函数名。

成功会输出 `[FRAMEQA] fast fallback fast verified`。先核对常规树计数，再给最后一个子节点增加自定义保存方法，确认调用顺序与可见状态。删除该自定义方法后确认快速路径恢复。片段不修改实际生物或核心类。正式计时不加载此片段。

## 早期 1.1.6 和 1.1.7 修复验证

[stability117.lua](stability117.lua) 是早期联机回归输入。它会创建及移除不保存的实体，需要一名已进入地面世界的玩家。客户端在独立测试模组里等待 HUD 就绪，将片段和 `stability(GLOBAL,true)` 放入同一作用域。专服在玩家进入后将片段和 `stability(_G,false)` 放入同一作用域。

核对两端的 `[FL117] ok` 与 `[FL117] teleport`。方法命中数依次是停止跟随、闹鬼状态、位置、旋转、四向朝向、物理传送和实体移除。取不到诊断计数时只能确认功能断言。其他历史脚本需配套的旧版测试环境。当前发布的实测范围见[兼容性核对](../../兼容性核对.md)。

## 本次服务端测试输入

可使用 Python 3 运行 [inputs140.py](inputs140.py) 复核 [夜间蜘蛛](longnight.lua)、[基础轨迹](motion140.lua) 和 [接触点](contact140.lua) 三种输入。该工具只在内存中生成临时模组的脚本文本并比对 SHA-256，不启动游戏或改写文件。测试驱动用 [probe_status.lua](probe_status.lua) 读取 JIT 状态。夜间蜘蛛组每段约 10 秒、300 个逻辑帧，表中采用高精度计数器的 `qpc_tps`，每段结束后检查存活、活动和位置变化。

混战输入还需相匹配的[公开场景](https://github.com/f1sherb0y/StarveJIT/tree/6f3672ba80689bf317a1b156c2c976e070f6906d/tests/dst_gameplay/stress)目录。命令为 `python -B tests/live/inputs140.py --stress <含两个公开脚本的目录>`。它先核对输入版本，再结合 [计数逻辑](diagnose140.lua) 等测试文件重建 20 秒与 45 秒的客户端无关测试输入。只读验证脚本不会联网。该校验只针对 Lua 输入，存档、驱动环境与机器负载同样会影响结果。
