# FrameLab for Don't Starve Together

[简体中文](README.md) · [14 client settings](client/README.en.md) · [4 server settings](server/README.en.md) · [Changelog](CHANGELOG.en.md) · [Build](BUILD.md) · [Downloads and verification](docs/release-1120-1100/README.md#english)

**Author · 大雄(山哥)** | Windows x64 | Tested with DST 768736 and the [standard edition of DontStarveLuaJIT2 3.7.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=english)

Use FrameLab Client on your own PC to reduce loading work, try faster cave transfers and batch animation draws. Use FrameLab Server on the host to improve world simulation. The two mods work independently. You can use both when hosting and playing on one machine.

| Where you play | Edition | Main features | Steam Workshop |
| --- | --- | --- | --- |
| Joining a server or playing locally | [Client 1.12.0](client/README.en.md) | RAM prefetch, fast joining, cave transfers, R1 / R2 / R3 rendering, ordered packet processing and a six-page status panel | [Client](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english) |
| Hosting a world or running dedicated shards | [Server 1.10.0](server/README.en.md) | Large saves, collision detection, spatial queries, creature AI, replication and shard diagnostics | [Server](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english) |

[Client ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-ClientMod-768736-v1.12.0.zip) · [Server ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-WorldMod-768736-v1.10.0.zip) · [Combined ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-Win64-768736-World1.10.0-Client1.12.0.zip) · [SHA-256](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/SHA256SUMS.txt)

[Release notes](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768736-c1.12.0-s1.10.0) · [Source ZIP for this release](https://github.com/dax-sg/DST-FrameLab/archive/refs/tags/win64-768736-c1.12.0-s1.10.0.zip)

## Updating an existing installation

1. Keep your Workshop subscriptions and saves. Back up the world if you host. Wait for Steam to finish downloading, then quit and relaunch. Restart both Master and Caves on a dedicated server. Returning to the menu leaves native DLLs loaded.
2. Enable the standard edition of DontStarveLuaJIT2. It loads the unsigned `FrameLabClient.dll` or `FrameLabWorld.dll` from the mod folder. Enable only one copy of each edition.
3. The client keeps all 12 settings from 1.10.0. The new `StatusPanel` button defaults on and the `R3Mask` experiment defaults off. The server keeps all four settings from 1.8.0. Existing R3 and transfer choices carry over.
4. To install manually, extract the complete `FrameLabClient` or `FrameLab` folder into `mods`. Keep scripts and licenses together. Source archives require a [build](BUILD.md#english). The `localmod` directories alone lack the native modules and shared Lua files.

## Check what is running

Click **FrameLab** at the bottom right of the main or pause menu. The panel follows the game language. Chinese locales `zh`, `zhr` and `zht` use Chinese. Other locales use English. Green means running or in compatibility mode, yellow indicates a wait, restart or partial fallback, and red flags startup or conflict issues. A covered menu resumes button updates after it becomes active again.

| Run locally on | Command | Result |
| --- | --- | --- |
| Client | `c_framelab_panel()` | Opens Runtime, Features, Compatibility, Rendering & Tween, RAM loading, and Saves & transfers. Works even with the button hidden |
| Both | `c_framelab_health()` | Compare mod metadata, script, host and actual DLL. Expect **1.12.0 / 11200** on the client and **1.10.0 / 11000** on the server |
| Master and Caves separately | `c_framelab_shard()` | Five groups of local shard diagnostics. Remote shard state stays on the server |
| Both | `c_framelab_save()` | Last read result. A decoded map still needs world initialization |

## Loading, transfers and large saves

- **RAM loading and client prefetch default on.** Buffers are released on exit. No large disk cache is built. Network delays, host readiness, asset creation and mod startup still affect total time.
- **Fast cave transfers default off.** The client tries to reuse its Lua state after checking map origin, world settings, topology and active assets. When necessary, it falls back to the game's transfer path. The success counter advances only after setup and entry notifications finish.
- **Large save support defaults to Automatic.** On a LuaJIT per-function constant limit, supported maps and prefab groups can be read in memory. The original save format is preserved. Recovery cannot repair arbitrary corruption.
- The server keeps `BulletStepMode=0`, stock physics substeps, collision callbacks and AI decision order. CPU splitting is off by default. Select Auto (same PC) on both sides to try it when hosting locally.

## R3, animation interpolation and WildRender

| Combination | Setup and expected result |
| --- | --- |
| FrameLab alone | R1 and distant R2 apply where supported. Try R3 for nearby crowds. Restart and watch saved draws |
| R3 + [DST Animation Tween 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071) | Enable R3 and interpolation, disable the WildRender native plugin and restart. Check page 4 while creatures move in the same world |
| [WildRender 1.0.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3858124859) + Animation Tween | WildRender owns drawing. If R3 is requested, `-2` means FrameLab has yielded. Compatible queries and RAM loading remain available |

R3 and interpolation can be used separately. R3 or interpolation pauses R2 and legacy batching. Special or unknown draws follow the original path. Avoid stacking StarveJIT, duplicate loaders or a second transfer plugin. See the [client compatibility guide](client/README.en.md).

## Evidence and source

Two local, offline runs on 768736 covered the surface, ordinary caves and the return trip. All four transfers completed with zero fallbacks and zero skipped physics substeps. The runs used different renderers. Large saves were checked separately offline. These results do not predict public server performance or compatibility with every mod.

- [Release checks](docs/release-1120-1100/README.md#english) · [Detailed test conditions in Chinese](验证记录.md) · [Previous release](docs/release-1100-180/README.md)
- [Client source](client/src/) · [Server source](server/src/) · [Shared loader](loading/) · [Build profiles](profiles/) · [Health checks](loading/scripts/framelab_health.lua) · [Panel](client/localmod/FrameLabClient/framelab_panel.lua)
- [Technical notes](技术说明.md) · [Loading and transfers](11项功能核对.md) · [CPU split](client/CPU分核.md) · [Earlier tests](docs/workshop-20261215/README.md) · [Credits and licenses](NOTICE.md)

Maintained by 大雄(山哥). FrameLab uses DontStarveLuaJIT2 and adapts parts of StarveJIT. Upstream credits and licenses are included. This is an independent project with no official affiliation with Klei or the upstream projects.
