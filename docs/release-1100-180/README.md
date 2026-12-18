# 版本与文件核验 · Release verification

[首页](../../README.md) · [English](../../README.en.md) · [更新日志](../../CHANGELOG.md) · [Build](../../BUILD.md)

**大雄(山哥)** · 2026-12-18 · Windows x64 · DST 768513 · DontStarveLuaJIT2 3.7.0 standard

| 模组 / Mod | 版本 / Native build | Steam Workshop | 内容清单 / Manifest | 重构建与工坊一致 / Matched |
| --- | --- | --- | --- | ---: |
| [客户端 / Client](../../client/README.md) | 1.10.0 / 11000 | [3856217180](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180) | `581653498728710035` | 20 / 20 |
| [服务端 / Server](../../server/README.md) | 1.8.0 / 10800 | [3856217184](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184) | `8580496269703300830` | 20 / 20 |

## 下载与编译核验

工坊发布后已通过匿名下载核对两端文件。使用本仓库的 CMake 工程和[列出的工具链](../../BUILD.md)重新构建，包含原生 DLL、Lua 脚本、图标、插件信息和许可在内的 40 个文件与当次工坊内容逐字节相同。安装包将数字目录改为手动安装所需的 `FrameLabClient` 和 `FrameLab`。每个 ZIP 均已解压核对。更换工具链后哈希可能变化。

- [运行包 SHA-256](SHA256SUMS.txt)　适用于 `build.py` 生成的客户端、服务端和双端 ZIP。GitHub 自动生成的源码包不在此清单中。
- [解压后的逐文件 SHA-256](files.json)　含工坊条目、清单号及两个完整的目录。`python -B build.py --run-tests --verify` 可执行重建与核对。
- 使用 PowerShell 核对本地下载可执行 `Get-FileHash -Algorithm SHA256 .\FrameLab-*.zip`，按文件名与清单逐项比较。

## 离线复核

| 检查 | 客户端 | 服务端 |
| --- | ---: | ---: |
| 原生入口及行为检查 | 762,656，失败 0 | 900,949，失败 0 |
| 物理精度对照 | 11,232，差异 0 | 11,232，差异 0 |
| 查询矩阵 | 1,572,480，差异 0 | 1,572,480，差异 0 |
| R3 控制器 | JIT 开关各 1,662 项 | 不适用 |
| AI 随机对照 | 不适用 | JIT 开关各 800 组 |

共用加载器 CTest 通过 18 / 18，含请求与存档读取的 JIT 和解释模式。另用 768513 游戏脚本及前置 3.7.0 的 Lua 运行库通过普通数据、650,000 个数值、70,000 对坐标、80,000 条记录、实体分组与网络地图的[离线回归](../../loading/tests/verify_saves.py)。

## 实机验证范围

[大存档联机记录](../../验证记录.md)来自隔离的本机回环联机。洞穴地图添加了测试数据，保留原生生物数量。服务器读取 25,115,893 字节解压文本，原版尝试与恢复合计 1,925 ms。客户端下洞收到 23,276,553 字节解压文本，地图读取回调 1,090 ms，回地面回调 71 ms。以上是读取环节用时，无法代表整个进服或切换时间。两次快速跳转回退为 0，三个进程跳过的物理子步均为 0。

实机验证后，每端只修改了 `modinfo.lua` 的作者字段。两端各有 19 个文件与当时的实测文件逐字节相同。本次同步 GitHub 仅重新编译和执行离线测试。R3 与补帧共同启用的实机验证范围见 [R3 说明](../../R3渲染说明.md)。

## English

The rebuilt runtime matched all 40 files in the verified Workshop downloads, including both native DLLs. The manual ZIPs use local mod folder names. [SHA256SUMS.txt](SHA256SUMS.txt) covers the three runtime ZIPs. [files.json](files.json) covers each extracted file. Generated source archives have different contents.

All 18 loader tests passed. Each role had zero differences across 11,232 physics cases and 1,572,480 query comparisons. The separate live session used a fresh world with extra map data to trigger the compiler limit. Both cave transfers succeeded without fallback or skipped physics substeps. Read timings above measure parts of the load, not total connection time. Only the author field changed after that session. The current GitHub check was an offline rebuild and regression run.
