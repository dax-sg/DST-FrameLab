# P17.2 · 发布核验 / Release verification

[项目首页](../../README.md) · [English overview](../../README.en.md) · [构建 / Build](../../BUILD.md) · [Release](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768999-c1.15.0-s1.12.0)

2026-12-27 (UTC+8) · Windows x64 · DST 768999 · DontStarveLuaJIT2 3.7.1 · V8 `81704` · 大雄(山哥)

## 工坊回下载与重新构建 / Workshop downloads and rebuild

公开版从源码重新编译，31 项离线测试通过。安装目录共 46 个文件，包括两个 DLL。逐文件 SHA-256 与工坊发布后匿名回下载的相应内容一致。表中的清单号固定到这次发布，工坊后续更新时可能变化。

The public source build passed 31 offline tests. All 46 installed files, including both DLLs, matched the corresponding Workshop downloads byte for byte. The manifest IDs identify this release and may change on future updates.

| 角色 / Role | DLL ID | Workshop manifest | Files | DLL SHA-256 |
| --- | --- | --- | --- | --- |
| [客户端 / Client 1.15.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=schinese) | `11500` | `2151776327376005952` | 23 / 23 | `3c9cab74173848752fbfa4ee534f79a2bbafb23692b9ea9b2f1dd1eccd970c20` |
| [服务端 / Server 1.12.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=schinese) | `11200` | `3840892980878456647` | 23 / 23 | `b88f24c64ed669561bae4c98fed7193c15401d26ae25d8c4b61bc58cbc2fb66e` |

[按角色分组 / By role](files.json) · [按安装路径 / By path](mod-files.json) · [运行包校验值 / ZIP checksums](SHA256SUMS.txt)

| 运行包 / Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [FrameLab-ClientMod-768999-v1.15.0.zip](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-ClientMod-768999-v1.15.0.zip) | 1,986,534 | `61eb0add139c265c5f927ef3f8b7f4b66b5779cb601e321f7578180cb46bd575` |
| [FrameLab-Win64-768999-World1.12.0-Client1.15.0.zip](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-Win64-768999-World1.12.0-Client1.15.0.zip) | 3,595,068 | `0c3eae09745591ce7f31be8dfeda8f1b4a6423b1b7e6f0fb9a5700bed4d344bd` |
| [FrameLab-WorldMod-768999-v1.12.0.zip](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-WorldMod-768999-v1.12.0.zip) | 1,608,556 | `308d15431e308caa707d79ef46eb36d463d287200daec88e3c6c7dd2101d707d` |

解压后按相对路径比对。工坊根目录使用数字 ID，GitHub 运行包使用 `FrameLabClient/` 和 `FrameLab/`。合并包包含同一套文件。GitHub 自动生成的源代码 ZIP 和 tar.gz 不含编译好的 DLL。

For a file comparison, map Workshop item folders to `FrameLabClient/` and `FrameLab/`. The combined runtime archive contains the same two sets. The automatically generated source ZIP and tar.gz contain source code only.

```powershell
Get-FileHash -Algorithm SHA256 -Path .\FrameLab-*.zip
Get-Content -LiteralPath .\SHA256SUMS.txt
```

## 游戏内验证 / In-game verification

以下结果来自本次工坊发布时的隔离实测。旧客户端 1.14.1、旧服务端 1.11.2 覆盖升级后，原来的配置保持不变。重新打开快速加载后，地面和洞穴中丰耘秘境的十个模块都可再次读取。详见[中文实测记录](../../验证记录.md)。

The Workshop release check used an isolated Windows host and a local client. In-place upgrades from Client 1.14.1 and Server 1.11.2 preserved the settings. Six language environments were checked. All 41 client choices and nine server choices were recovered in configuration tests. For the travel check, Fast loading was turned back on after upgrading both shards.

| 阶段 / Stage | 到 HUD / To HUD | 模块 / Modules | 预制物 / Prefabs | 补帧增量 / Tween delta | 累计跳转 / 回退 · Transfers / fallbacks | 物理跳步 / Skipped substeps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 进服 / Join | 65.236 s | 10 / 10 | 382 | 1,065 | 0 / 0 | 0 |
| 下洞 / To caves | 2.654 s | 10 / 10 | 382 | 2,509 | 1 / 0 | 0 |
| 回地面 / To surface | 2.847 s | 10 / 10 | 382 | 7,101 | 2 / 0 | 0 |

进服计时包含资源准备与选角。跨层计时从来源分片触发迁移后算到目的地 HUD。这是一轮短时兼容性检查，无法据此预测其他存档的速度或排除偶发等待。

Joining includes asset preparation and character selection. Travel runs from migration on the source shard to the destination HUD. These observations describe one short compatibility run. They cannot predict other worlds' timings or rule out occasional long waits.

- **丰耘秘境 / Harvest Mysterious Realm 1.1.4.6** — 旧版普通目录复现时各分片 21 条 Lua 缺失记录，修复后两边均为 0。The original loader can resolve runtime modules after a directory miss. Each shard went from 21 missing-module messages to zero. Separate crop animation ZIP warnings also appeared in the baseline without FrameLab.
- **DST 动画补帧 / DST Animation Tween 0.1.14** — 三段均记录到插值增长。Interpolation increased at all three stages. A separate run of this same revision without WildRender confirmed R3 and Tween active together.
- **野生渲染加速 / WildRender 1.0.0** — 野生接管时 R3 显示 `-2`。With WildRender loaded, FrameLab yielded the rendering path. WildRender reduced submissions in eight of nine recorded windows. Some Harvest shader messages also appeared in the control without FrameLab. Individual effects were not visually checked.
- **范围 / Scope** — 实机使用游戏自带房主程序。专服只验证脚本和配置。The live test used the in-game host. Standalone checks covered scripts and configuration. No public internet session or long-duration stress test was performed.
