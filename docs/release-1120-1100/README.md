# FrameLab 768736 · 版本与文件核验

[项目首页](../../README.md) · [English](#english) · [中文更新日志](../../CHANGELOG.md) · [English changelog](../../CHANGELOG.en.md) · [编译说明](../../BUILD.md)

**大雄(山哥)** · Windows x64 · 2026-12-20 · DST 768736 · DontStarveLuaJIT2 3.7.0

## 工坊版本

| 端 | 版本 / 构建号 | 工坊内容清单号 | 文件 | 解压后字节 |
| --- | --- | --- | ---: | ---: |
| [客户端](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=schinese) | 1.12.0 / 11200 | `2932562343897866687` | 22 | 5,178,813 |
| [服务端](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=schinese) | 1.10.0 / 11000 | `8587995139409934757` | 21 | 3,382,734 |

通过 SteamCMD 匿名下载到独立目录，安装清单号与工坊公开接口一致。两端 43 个文件逐项通过 SHA-256 校验。客户端新增 `framelab_health.lua`、`framelab_panel.lua`，服务端新增 `framelab_health.lua`。请保留完整文件夹。安装包不包含游戏或前置。

## 校验运行包

[逐文件 SHA-256](files.json) · [运行包 SHA-256](SHA256SUMS.txt) · [实测条件和限制](../../验证记录.md)

| 运行包 / Package | 字节 / Bytes |
| --- | ---: |
| [FrameLab-ClientMod-768736-v1.12.0.zip](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-ClientMod-768736-v1.12.0.zip) | 1,696,770 |
| [FrameLab-WorldMod-768736-v1.10.0.zip](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-WorldMod-768736-v1.10.0.zip) | 1,348,844 |
| [FrameLab-Win64-768736-World1.10.0-Client1.12.0.zip](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-Win64-768736-World1.10.0-Client1.12.0.zip) | 3,045,592 |
| [SHA256SUMS.txt](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/SHA256SUMS.txt) | 324 |

将下载文件放在同一目录，在该目录通过 PowerShell 运行以下命令。将结果与 [SHA256SUMS.txt](SHA256SUMS.txt) 的同名条目比较。源码归档与运行包内容不同。

```powershell
Get-ChildItem -File -Filter 'FrameLab-*.zip' | Get-FileHash -Algorithm SHA256
```

## 本轮复核结果

- 用公开源码运行 `python -B build.py --run-tests --verify`，19 项 CTest 全部通过。干净编译的 43 个文件及三个 ZIP 与上述清单一致。编译器和压缩库版本见 [BUILD.md](../../BUILD.md)。
- 客户端 762,918、服务端 900,976 项原生与预检检查通过。两端各 11,232 组物理对照均为零差异。超限数据测试覆盖 65 万个单元、7 万组坐标、8 万条记录。健康诊断在 LuaJIT 开启和关闭编译时各通过 2,500 项断言。
- 通过实际配置加载代码与模拟文件环境检查 8 条旧版本升级路径、6 种语言输入、默认与自定义配置，共 96 组。前置包读取 8 个场景通过。另做 144 组客户端菜单模拟。此处没有对用户的 Steam 账户进行升级操作。
- 在工坊下载文件的本地副本上实测主菜单，核对中英文按钮、六页字段、翻页与关闭。分片验证来自同版发布前测试。R3 与补帧、野生渲染加速与补帧各跑一轮，普通洞穴共四次迁移成功，零回退、零物理跳步。未在本次 GitHub 同步时重新启动游戏。

## English

The Workshop client is **1.12.0 / 11200** and the server is **1.10.0 / 11000**. The table above identifies the exact Steam manifests. The client has 22 files and the server has 21. Keep the folder and licenses intact.

Compare a downloaded runtime ZIP with [SHA256SUMS.txt](SHA256SUMS.txt). Use [files.json](files.json) to check extracted files. Source ZIPs and tarballs are separate and require a [build](../../BUILD.md#english).

- Independent anonymous SteamCMD downloads matched all 43 files. A clean build passed 19 CTest cases and reproduced all 43 runtime files and three ZIP hashes with the documented toolchain.
- Native checks passed on both sides with zero differences in 11,232 physics cases per role. Offline large save fixtures covered 650,000 cells, 70,000 coordinate pairs and 80,000 records. Health tests passed 2,500 assertions each with JIT on and off.
- Upgrade simulations covered eight starting versions, six language inputs and two settings patterns, for 96 combinations. There were also eight package reader scenarios and 144 menu simulations. Automatic delivery to individual Steam accounts was outside the test.
- A real offline main menu run used a local copy of the downloaded Workshop client. Both languages, all six pages and the return controls were checked. Two earlier offline runs with the same native builds completed four surface and cave transfers with no fallbacks or skipped substeps. One used WildRender and the other used R3. Both had Workshop Animation Tween 0.1.14. These were ordinary caves. The large save fixtures were separate.
