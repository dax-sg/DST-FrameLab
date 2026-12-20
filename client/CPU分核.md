# CPU 分核使用说明

适用于 Windows 64 位的 FrameLab 客户端 1.12.0 和服务端 1.10.0。**默认关闭**。适合同一台电脑在同一 Windows 登录会话里运行客户端和独立的世界模拟进程，尤其是开房后本机服务器也在大量计算的场景。只有一端启用时，其他优化仍按原有设置运行。

## 如何开启

1. 退出游戏和本机专服。保留 DontStarveLuaJIT2，停用同端旧版 FrameLab。使用本地包时，把运行包里的 `FrameLabClient` 和 `FrameLab` 放在游戏 `mods` 下。源码压缩包无需安装。不要把 DLL 单独复制到 `bin64`。
2. 进入游戏，在客户端模组列表启用「FrameLab · 客户端优化」，将「CPU 分核」改为「同机自动」。
3. 在要玩的世界的服务器模组列表启用「FrameLab · 服务端优化（房主 / 专服）」，将相同选项改为「同机自动」。保存设置后完整重启游戏和本机专服。已有的旧配置不含新选项时等同关闭。
4. 进世界待角色出现后等几秒，在客户端本地控制台和房主有权限的服务器控制台分别执行 `c_framelab()`。两边的最新状态都为 `cpu_split=active` 才表示配对和分核均成功。菜单与加载过程可能先显示 `idle` 或 `waiting`。

使用独立专服时，可在分片已有的 `modoverrides.lua` 里合并本地服务端模组的配置。保留原有的其他模组和该模组的其他选项。仅修改要使用的分片。客户端仍需自行开启。

```lua
["FrameLab"] = {
    enabled = true,
    configuration_options = { CpuSplit = 1 },
},
```

若要恢复 Windows 调度，将任意一端设回「关闭」并重启，或把上述数值改为 `0`。推荐两端都关闭，以免单端等待配对。无需管理员权限、命令行启动器或常驻工具。加入他人的远程服务器时，自己的电脑没有对应的本地服务进程，保持原调度。

## 自查

| 日志 | 含义及操作 |
| --- | --- |
| `off` | 默认关闭。此功能没有注册定时任务，也没有设置进程亲和性。检查两个模组和各自的选项。 |
| `idle` | 已选择自动，正在等待世界、玩家或有效的存档会话。 |
| `waiting` | 正在等待同一台电脑上的另一端。检查两端版本、选项、登录会话及是否已进入同一世界。 |
| `active` | 此进程已设置并回读核心范围。两端各检查一次。 |
| `unsupported` | 无法可靠识别核心分组或可选核心不足，沿用系统调度。 |
| `restricted` | 进程已有亲和性限制或默认 CPU 集受限，优先保留现有安排。 |
| `external` | 检测到应用或用户另行调整了进程的亲和性，本次不再覆盖。 |
| `busy` | 同角色已存在同名配对标记，跳过本次配对。检查是否有重复进程。 |
| `unavailable` / `system_error` | 缺少接口、调用失败或运行包不匹配。检查安装目录，完全退出并重启。 |
| `restore_failed` | 系统未能确认或恢复原范围，请完全退出这次游戏和专服进程。 |

若脚本要读取状态，使用 `FrameLabSnapshot().cpu_split`。这里报告最近一次检查的状态。正常进入世界后，开启的一端约每秒检查一次。游戏完全挂起时，恢复可能等到游戏继续执行。CPU 分核不改变泛光、渲染帧率上限、AI 频率、物理子步及补帧策略。

## 工作方式与限制

- 客户端使用世界会话和自己在该世界的玩家标识生成本机临时标记。服务器只检查当前在线玩家，确认本机存在对应客户端后才响应。两端独立读写自己进程的亲和性，无需向其他玩家发送消息。原始标识不写入分核日志和标记名称。标记用于本机协作，不能用作身份认证。
- 仅支持单个 Windows 处理器组。检查物理核心和逻辑线程的对应关系，优先选择 Windows 报告的最高性能等级。同级既有多线程核又有单线程核时，优先从多线程核中选取。可选的同类核心少于 4 个、核心信息不完整或进程已有限制时直接跳过。
- 从可选核心的前后两半选出一半，最多 4 个，服务端每个选中核心只使用一个逻辑处理器。客户端使用未被选中的完整核心，包括余下的性能核和能效核。选中核心上的其他硬件线程仍可由系统和其他应用使用。这里没有给某个程序独占核心。
- Windows 进程亲和性约束整个进程，也可能被新建的子进程继承。已有的进程级亲和性或默认 CPU 集受限时跳过。单独的线程级调度规则不在检查范围内。正在使用此类工具时建议关闭。退出世界、配对消失或关闭 Lua 状态时，只有当前范围仍等于本功能设置的范围才恢复。运行期间检测到外部修改则让出控制。
- 本次实机覆盖地面 Master 和同机图形客户端。洞穴、不同 Windows 登录会话、异地联机、多台机器和其他型号处理器没有做同等实机测试。跨电脑或跨登录会话无法通过本机标记配对。物理分组和是否有收益取决于处理器、系统负载、游戏场景和其他模组。客户端可能因可用核心减少而变慢，建议在自己的常用世界中对比开关。

### Windows 接口参考

核心枚举使用 [GetLogicalProcessorInformationEx](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlogicalprocessorinformationex) 与 [PROCESSOR_RELATIONSHIP](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-processor_relationship)。进程限制检查使用 [GetProcessAffinityMask](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessaffinitymask) 和 [GetProcessDefaultCpuSets](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessdefaultcpusets)。设置与子进程继承规则见 [SetProcessAffinityMask](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setprocessaffinitymask)。本机会话内的临时事件见 [CreateEventW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw)。

## 本地包与版本核对

上次 768513 的分核复核使用客户端 1.9.1 和服务端 1.7.2。核验时 CPU 分核保持关闭，分核选择和恢复逻辑单独做了离线测试。

**历史基线。** 测试环境为 Windows x64、Intel Core i7-12700F、DST 765779 与 DontStarveLuaJIT2 3.6.1 普通版。本地实测的服务端使用逻辑处理器 `4、6、12、14`，客户端使用 `0–3、8–11、16–19`。这些编号由拓扑自动算出，其他电脑的结果会不同。默认、单端开启、双端开启、退回菜单和高负载下的配对检查都已通过。客户端仍保留 R1、R2，默认关闭高空自适应泛光。服务端保留 FindEntity、生物 AI 和原有的物理精度。

如果只想使用已有优化，保持两个「CPU 分核」选项关闭即可。Windows 可能已经能很好地安排两端，开启后也可能出现客户端变慢等情况。不要把同机逻辑 TPS 的变化当作画面 FPS 的变化。
