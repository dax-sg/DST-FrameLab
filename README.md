# FrameLab · 饥荒联机版

[English](README.en.md) · [客户端指南](client/README.md) · [服务端指南](server/README.md) · [更新日志](CHANGELOG.md) · [下载正式版](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768999-c1.15.0-s1.12.0)

**客户端 1.15.0 · 服务端 1.12.0**　|　V8 P17.2 · 81704　|　作者 **大雄(山哥)**

FrameLab 为《饥荒联机版》Windows 64 位玩家和房主减少重复加载、动画绘制及实体查询开销。两端可独立使用，各带一个主 DLL。加速缓存只放在内存里，退出后释放。默认保留原版物理步长、子步和碰撞回调。

> 本版修复了启用快速加载时，丰耘秘境等模组明明安装完整却提示找不到 Lua 模块的问题。如果你为此关闭过快速加载，升级后请自行重新开启。地面和洞穴分别设置，保存后完整重启。

## 我该装哪一个？

| 玩法 | 安装位置与作用 | 工坊订阅 | 手动下载 |
| --- | --- | --- | --- |
| 加入别人的房间 | [客户端 1.15.0](client/README.md) 负责本机进服、资源预读、洞穴往返和渲染。房主无需安装。 | [3856217180](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=schinese) | [客户端 ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-ClientMod-768999-v1.15.0.zip) |
| 自己开房或管理 Windows 专服 | [服务端 1.12.0](server/README.md) 负责分片启动、读档、物理、实体查询和部分生物 AI。访客无需订阅服务端。 | [3856217184](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=schinese) | [服务端 ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-WorldMod-768999-v1.12.0.zip) |
| 同一台电脑同时开房和游玩 | 客户端用于本机，服务端用于世界。可分别配置，也可在两端开启自动分核。 | 订阅上面两项 | [双端 ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-Win64-768999-World1.12.0-Client1.15.0.zip) |

**验证环境**　Windows x64、DST 768999、[DontStarveLuaJIT2 普通版 3.7.1](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=schinese)。前置会从模组目录加载未签名的原生 DLL，请确认来源。请勿同时使用 StarveJIT。其他游戏版本的支持取决于可用的版本配置和运行时检查。

1. 安装并启用前置。订阅相应的 FrameLab 条目，在客户端模组或世界模组中启用。使用专服时参照[分片配置示例](server/README.md)。
2. 手动安装可将运行包里的 `FrameLabClient/` 或 `FrameLab/` 放到游戏的 `mods/`。保留目录结构，同一端只启用一份。GitHub 的 Source code 压缩包需要先编译。
3. 从客户端 1.14.1、服务端 1.11.2 升级可沿用原订阅和设置。先保存并备份世界，等下载完成后完全退出并重启游戏和两个分片。只退到主菜单不会重新载入 DLL。

## 怎么确认已经生效？

- **客户端**　打开主菜单或暂停菜单的 FrameLab 按钮，第一页应显示 `1.15.0 / 81704`。按钮隐藏时可在控制台输入 `c_framelab_panel()`。七页状态面板随中文或英文环境切换。
- **服务端**　在地面、洞穴分别运行 `c_framelab_health()` 和 `c_framelab_modules()`。服务端应为 `dll=11200`，修订为 `81704`。客户端对应 `dll=11500`。本机面板不代替服务器日志。
- **默认设置**　首次安装开启快速进服或加载、客户端资源预读和自动大存档兼容。快速跳转、R3、CPU 分核和加载分析默认关闭。两份指南列出了全部 14 项客户端和 4 项服务端设置。

## 兼容性与边界

| 搭配 | 本版行为 |
| --- | --- |
| [丰耘秘境 1.1.4.6](https://steamcommunity.com/sharedfiles/filedetails/?id=3609964985&l=schinese) | 目录找不到文件时让原加载器继续查找运行时提供的 Lua 模块。双分片复测的 10 个模块均可读取。真实脚本错误仍会上报。 |
| [DST 动画补帧 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071&l=schinese) | 补帧负责插值。可同时启用 R3，后者按提交顺序合并相邻且兼容的绘制。旧合批与 R2 会按兼容规则暂停。 |
| [野生渲染加速 1.0.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3858124859&l=schinese) | 野生接管渲染时，R3 的 `-2` 表示主动让出。需要用 FrameLab 的 R3 时，停用对方原生渲染插件后完整重启。内存加载及适用的实体查询可继续工作。 |
| 独立快速加载 | 同类加载器接管 ZIP 或跳转时，FrameLab 让出相应路径。要用内置跳转，请保留一个跳转提供方并重启。 |

同档测试覆盖了从上一版升级、进服、下洞和回地面。作物动画资源及部分自定义着色器仍可能出现独立提示。加载时间也受目标分片、网络和模组组合影响。详见[实测记录](验证记录.md)和 [R3 说明](R3渲染说明.md)。

## 下载核验与源码

[运行包 SHA-256](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/SHA256SUMS.txt) · [46 个文件的比对结果](docs/release-1150-1120/README.md) · [本版源码 ZIP](https://github.com/dax-sg/DST-FrameLab/archive/refs/tags/win64-768999-c1.15.0-s1.12.0.zip) · [从源码构建](BUILD.md) · [来源与许可](NOTICE.md)

[客户端](client/)和[服务端](server/)分别保留各自的入口、Lua 脚本和测试。[共享核心](core/)负责模块生命周期与状态隔离，[加载器](loading/)负责内存预读、解压和跳转，[版本配置](profiles/)记录适配范围。维护者可先读 [V8 架构与维护](架构与维护.md)。

遇到问题时，请附上游戏版本、前置版本、出错的客户端或分片、复现步骤，以及首次报错附近的日志。请移除账号、令牌、服务器密码和个人路径。
