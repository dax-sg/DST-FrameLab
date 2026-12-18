# FrameLab · 饥荒联机版优化

[English](README.en.md) · [客户端说明](client/README.md) · [服务端说明](server/README.md) · [更新日志](CHANGELOG.md) · [编译](BUILD.md) · [版本核验](docs/release-1100-180/README.md)

**作者　大雄(山哥)**　|　Windows x64　|　实测 DST 768513　|　[DontStarveLuaJIT2 普通版 3.7.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=schinese)

FrameLab 有两个可以独立使用的模组。加入别人的世界，用客户端优化本机加载和绘制。想让密集基地、战斗和洞穴的世界模拟更流畅，在房主或专服上启用服务端。同机开房可以同时用两端。

| 版本 | 安装位置 | 主要功能 | 订阅 |
| --- | --- | --- | --- |
| [客户端 1.10.0](client/README.md) | 本机「客户端模组」 | 纯内存预取、进服与下洞、R1 / R2 / R3 渲染、分帧收包 | [Steam 工坊](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=schinese) |
| [服务端 1.8.0](server/README.md) | 房主或专服的每个分片 | 大型存档读取、碰撞与物理、空间查询、生物 AI、网络同步 | [Steam 工坊](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=schinese) |

**[下载 DST 768513 运行包](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768513-c1.10.0-s1.8.0)**　[客户端](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-ClientMod-768513-v1.10.0.zip) · [服务端](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-WorldMod-768513-v1.8.0.zip) · [双端合包](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-Win64-768513-World1.8.0-Client1.10.0.zip) · [SHA-256 校验清单](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/SHA256SUMS.txt)

## 安装与升级

1. 在要运行 FrameLab 的进程安装并启用 **DontStarveLuaJIT2 普通版**。前置从模组目录加载未签名的原生 DLL。只使用可信来源，保留完整目录，无需将 FrameLab 的 DLL 复制到 `bin64`。
2. 已订阅的玩家等待 Steam 更新即可。手动安装时，把上方对应的运行包解压到 `mods`，确认里面有 `FrameLabClient/modinfo.lua` 或 `FrameLab/modinfo.lua`。GitHub 的 Source code 是[需要编译的源码](BUILD.md)。
3. 同一端只启用一份。停用同端旧版、独立旧加载 DLL 和 StarveJIT。服务端升级前备份世界，分别启用地面与洞穴。玩家无需安装服务端模组。详见[专服配置示例](server/README.md#windows-专服配置示例)。
4. 旧配置键继续有效。完全退出游戏并重启对应分片。只回到主菜单可能沿用旧 DLL。`zh`、`zhr`、`zht` 使用中文介绍与选项，其余语言使用英文。

## 按场景选择配置

| 使用场景 | 建议 | 如何判断是否生效 |
| --- | --- | --- |
| 日常进服 | 保留默认快速进服、资源预取。预取默认 2 线程，动画缓冲预算 256 MiB | `print(FrameLabLoadingStatus())` 里的 `join=1` 表示脚本加载已接管 |
| 经常上下洞穴 | 客户端手动开启「快速跳转」，重启后切换分片 | `DSTFastJump.Diagnostics()` 查看成功次数、地图读取和回退。遇到需要重建的模组时按原流程切换 |
| 大型洞穴档 | 双端保留「大型存档兼容」自动恢复。服务端在每个分片启用 | 用 `c_framelab_save()` 区分普通读取、超限恢复和失败 |
| 远景或密集动画 | 先使用默认 R2。要尝试跨实体合批，在前置选择 Vulkan 或 D3D11，打开 R3 并重启 | `c_framelab()` 中 R3 的 `status=3` 表示发生过合批。间隔几秒查看 `saved` 是否增长 |
| 同机开服 | 可选在两端同时打开「CPU 分核」，默认关闭 | 同一世界中两端都显示 `cpu_split=active` 才表示配对成功 |

客户端有 [12 项设置](client/README.md#配置键与默认值)，服务端有 [4 项设置](server/README.md#配置键与默认值)。快速跳转、R3、高空自适应泛光和性能记录默认关闭。检查待重启的项目可查看 `FrameLabCompatibility().restart_options`。

## 这次更新解决了什么

- **超大型存档。** 先由游戏按原流程读取。只有 LuaJIT 报单函数超过 65,536 个常量时，才尝试在内存里还原受支持的世界数据表。地面、洞穴、分段数据、实体组和网络地图共用读取器。未知格式、损坏输入和超出预算的内容保留原有错误。不会重写存档、替换虚拟机或建立大型磁盘缓存。
- **客户端渲染。** R1 减少重复绘制设置，R2 在 Vulkan 远景合并同一动画的图层，R3 在条件允许时合并不同实体的相邻图层。R3 启用后暂停 R2 和旧动画合批。可选的 [DST 动画补帧](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071) 负责插值。R3 本身不补帧。
- **服务端负载。** 优化碰撞候选、标签和空间查询，减少生物 AI 重复判断。过载时按原版固定步长补算，保留物理子步和行为顺序。高负载下仍可能低于 30 TPS。跳过的物理子步可查 `skipped`。
- **兼容与回退。** 独立快速加载 1.3.1 已接管跨世界切换，或无法读取它的选项时，FrameLab 让出快速跳转并保留内存预读。使用 R3 或补帧时高空泛光可独立采样。游戏更新后遇到未知布局，部分原生优化会停用。

## 验证结果和边界

进世界执行 `c_framelab()`。客户端应显示 `1.10.0 / 11000`，服务端应显示 `1.8.0 / 10800`。菜单版本和实际加载情况不一致时，以对应进程的脚本版本和原生编号一起判断。

在 768513 的隔离联机测试中，地面、洞穴和客户端完成了一次下洞与回地面，快速跳转回退 0 次，三个进程跳过物理子步均为 0。测试在新世界的洞穴地图上追加结构化数据来触发常量上限。具体字节数、分项用时和限制见[实测记录](验证记录.md)。这组数据不能用来推算所有玩家的进服提速。

工坊动画补帧 0.1.14 与 R3 的 D3D11 联机记录来自客户端 1.9.1 和前置 3.6.1。本版通过了控制器离线回归，大存档联机时未开启 R3 或补帧。详见 [R3 渲染说明](R3渲染说明.md)。

## 源码与记录

- [客户端源码](client/src/) · [服务端源码](server/src/) · [共用加载器](loading/) · [存档读取器](loading/scripts/framelab_world.lua) · [快速跳转](loading/scripts/fastjump.lua)
- [技术说明](技术说明.md) · [加载与跳转的 11 项功能](11项功能核对.md) · [CPU 分核条件](client/CPU分核.md) · [发行包校验值](docs/release-1100-180/SHA256SUMS.txt)
- [历史工坊测试](docs/workshop-20261215/README.md) · [旧版查询回归](docs/findentities-151-141/README.md) · [765779 发布记录](docs/release-153-143/README.md) · [第三方来源和许可](NOTICE.md)

FrameLab 由大雄(山哥)维护。部分引擎优化改编自 StarveJIT。运行时使用 DontStarveLuaJIT2，保留各依赖的原作者与许可。项目与 Klei 及上游项目没有官方隶属关系。
