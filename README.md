# FrameLab · 饥荒联机版双端优化

[English](README.en.md) · [客户端 14 项设置](client/README.md) · [服务端 4 项设置](server/README.md) · [更新日志](CHANGELOG.md) · [源码构建](BUILD.md) · [下载与核验](docs/release-1120-1100/README.md)

**作者　大雄(山哥)**　|　Windows x64　|　实测 DST 768736　|　[DontStarveLuaJIT2 普通版 3.7.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=schinese)

FrameLab 可以分别优化玩家电脑上的加载与画面，以及房主或专服上的世界模拟。两端独立启用。想加快自己进服和下洞，选客户端即可。同一台电脑开房并游玩时，可以同时装两端。

| 用在什么地方 | 版本 | 主要功能 | 创意工坊 |
| --- | --- | --- | --- |
| 加入房间、自己游玩 | [客户端 1.12.0](client/README.md) | 纯内存进服、资源预取、快速跳转、R1 / R2 / R3、分帧收包、六页状态面板 | [订阅客户端](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=schinese) |
| 房主、地面和洞穴专服 | [服务端 1.10.0](server/README.md) | 大存档读取、物理碰撞、空间查询、生物 AI、同步和分片诊断 | [订阅服务端](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=schinese) |

[客户端运行包](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-ClientMod-768736-v1.12.0.zip) · [服务端运行包](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-WorldMod-768736-v1.10.0.zip) · [双端合包](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-Win64-768736-World1.10.0-Client1.12.0.zip) · [SHA-256](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/SHA256SUMS.txt)

[版本说明](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768736-c1.12.0-s1.10.0) · [本版完整源码 ZIP](https://github.com/dax-sg/DST-FrameLab/archive/refs/tags/win64-768736-c1.12.0-s1.10.0.zip)

## 老用户怎么更新

1. 保留原工坊订阅与存档。房主先备份世界。等 Steam 下载完成后完全退出并重开游戏，专服请重启 Master 和 Caves。返回主菜单不会重新加载原生 DLL。
2. 检查普通版 DontStarveLuaJIT2 已启用。前置从模组目录加载未签名的 `FrameLabClient.dll` 或 `FrameLabWorld.dll`。每端只启用一份，避免工坊版和同名本地副本重叠。
3. 客户端保留 1.10.0 的 12 项设置，新增 `StatusPanel` 默认开启、`R3Mask` 实验默认关闭。服务端保留 1.8.0 的 4 项设置。已有的快速跳转和 R3 偏好继续生效。
4. 手动安装请将完整的 `FrameLabClient` 或 `FrameLab` 文件夹解压到 `mods`。保留随包脚本和许可。源码需要[编译](BUILD.md)，单独复制 `localmod` 会缺少原生模块和共享脚本。

## 如何确认新功能在运行

在主菜单或暂停菜单右下角点 **FrameLab**。中文语言代码 `zh`、`zhr` 和 `zht` 使用中文，其他语言显示英文。绿色表示运行或兼容模式，黄色提示等待、重启或部分回退，红色提示启动或冲突问题。先关闭遮盖主菜单的提示页，按钮会在菜单恢复活动后刷新。

| 在哪里执行 | 本地控制台命令 | 查看什么 |
| --- | --- | --- |
| 客户端 | `c_framelab_panel()` | 运行环境、功能与回退、兼容性、渲染与补帧、纯内存加载、存档与跳转。隐藏按钮后仍可使用 |
| 两端 | `c_framelab_health()` | 客户端 **1.12.0 / 11200**，服务端 **1.10.0 / 11000**。对照模组信息、脚本、实际 DLL 和前置状态 |
| 地面和洞穴分别执行 | `c_framelab_shard()` | 当前分片五组本地诊断。客户端面板不读取远程服务器状态 |
| 两端 | `c_framelab_save()` | 最近一次读档的结果。解码完成后世界仍需初始化 |

## 加载、跳转与存档

- **默认开启**纯内存快速加载及客户端资源预取。进程退出后释放缓冲，不建立大容量磁盘缓存。加载速度仍受网络、服务器准备、资源创建和模组初始化影响。
- **快速跳转默认关闭**。启用后尝试复用当前 Lua 环境，下洞和回程都会检查世界设置、地图来源、拓扑及活动资源。条件不满足时走原版切换流程。只有重建和进入通知都完成才计成功。
- **大型存档兼容默认自动恢复**。LuaJIT 触及单函数常量上限时，尝试在内存中读取受支持的地图和实体分组，保留原存档格式。不能修复任意损坏。
- 服务端保留物理模式 `BulletStepMode=0`、子步、碰撞回调与 AI 决策顺序。CPU 分核默认关，同机开服时可在两端选择「同机自动」。

## R3、补帧和野生渲染加速

| 想用的组合 | 设置与预期 |
| --- | --- |
| 只用 FrameLab | 默认保留适用的 R1 和远景 R2。近处动画密集时可启用 R3，重启后观察节省的绘制数 |
| R3 + [DST动画补帧 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071) | 开启 R3 和补帧，关闭野生渲染加速的原生插件并重启。进入世界观察运动场景，在第 4 页确认连续采样 |
| [野生渲染加速 1.0.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3858124859) + 补帧 | 对方负责渲染。若同时请求 R3，`-2` 表示 FrameLab 已让出绘制。兼容的查询和纯内存加载仍可运行 |

R3 和补帧能分别使用。R3 或补帧工作时会暂停 R2 和旧合批。遇到特殊绘制或无法确认的状态时保留游戏绘制。请避免叠加 StarveJIT、重复加载器或第二套快速跳转插件。详见 [R3 与补帧说明](R3渲染说明.md)。

## 验证记录与源码

768736 离线双分片短测完成两轮下洞和回地面，共 4 次成功，0 回退、0 物理跳步。两轮使用不同渲染组合和普通洞穴。大型存档另有离线验证。这些结果不能推算公网速度或所有模组组合的表现。

- [工坊与构建核对](docs/release-1120-1100/README.md) · [测试条件与限制](验证记录.md) · [前一版记录](docs/release-1100-180/README.md)
- [客户端源码](client/src/) · [服务端源码](server/src/) · [共用加载器](loading/) · [版本配置](profiles/) · [状态诊断](loading/scripts/framelab_health.lua) · [客户端面板](client/localmod/FrameLabClient/framelab_panel.lua)
- [技术说明](技术说明.md) · [快速加载与跳转](11项功能核对.md) · [CPU 分核](client/CPU分核.md) · [历史测试](docs/workshop-20261215/README.md) · [第三方来源与许可](NOTICE.md)

FrameLab 由大雄(山哥)维护。部分引擎优化改编自 StarveJIT，运行时使用 DontStarveLuaJIT2。保留上游作者与许可。项目与 Klei 及上游项目没有官方隶属关系。
