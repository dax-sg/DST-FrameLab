# FrameLab for Don't Starve Together

[简体中文](README.md) · [Client guide](client/README.en.md) · [Server guide](server/README.en.md) · [Changelog](CHANGELOG.en.md) · [Download](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768999-c1.15.0-s1.12.0)

**Client 1.15.0 · Server 1.12.0** | V8 P17.2 · 81704 | By **大雄(山哥)**

FrameLab reduces repeated loading, animation drawing and entity lookup work on Windows x64. Install either role independently. Each ships one main DLL. Acceleration caches live in RAM and are released on exit. Default physics preserves the game's time steps, substeps and collision callbacks.

> This release fixes missing Lua modules when Fast loading is enabled with mods such as Harvest Mysterious Realm. If you switched it off as a workaround, enable it again on both the surface and caves. Save your changes and restart both shards.

## Which package do I need?

| How you play | Where it runs | Steam Workshop | Manual download |
| --- | --- | --- | --- |
| Join a friend's game | [Client 1.15.0](client/README.en.md) handles joining, prefetch, cave transfers and rendering on your PC. The host can play without it. | [3856217180](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english) | [Client ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-ClientMod-768999-v1.15.0.zip) |
| Host or run a Windows dedicated server | [Server 1.12.0](server/README.en.md) handles shard startup, saves, physics, entity queries and selected creature AI checks. Guests need no server mod. | [3856217184](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english) | [Server ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-WorldMod-768999-v1.12.0.zip) |
| Host and play on one PC | Enable the client for yourself and the server for the world. Each has its own settings. Optional CPU splitting requires both roles. | Subscribe to both above | [Combined ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-Win64-768999-World1.12.0-Client1.15.0.zip) |

**Tested with** Windows x64, DST 768999 and [standard DontStarveLuaJIT2 3.7.1](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=english). This prerequisite loads unsigned DLLs from the mod directory. Use a source you trust. Avoid running StarveJIT alongside FrameLab. Support for other game builds depends on the available profiles and runtime checks.

1. Install and enable the prerequisite. Subscribe to the relevant Workshop items, then enable them under Client Mods or Server Mods. Dedicated server operators can use the [shard configuration examples](server/README.en.md).
2. For a manual install, extract `FrameLabClient/` or `FrameLab/` into the game's `mods/` directory. Keep each folder intact. Enable one copy per role. GitHub's Source code archives require a build.
3. Updates from Client 1.14.1 and Server 1.11.2 preserve subscriptions and settings. Save and back up the world first. After the download completes, quit and restart the game and both shards. Returning to the menu keeps the old DLL in memory.

## Check your installation

- **Client** — Open FrameLab from the main or pause menu. Look for `1.15.0 / 81704` on page one. If the button is hidden, run `c_framelab_panel()`. The seven-page panel follows the game's language, with Chinese and English text.
- **Server** — Run `c_framelab_health()` and `c_framelab_modules()` on each shard. Expect `dll=11200` and revision `81704`. The client reports `dll=11500`. Check the server logs separately.
- **Defaults** — Fast joining or loading, client asset prefetch and automatic large save handling start enabled. Fast cave transfers, R3, CPU splitting and the loading profiler are opt-in. The guides list all 14 client settings and four server settings.

## Compatibility

| Combination | What to expect |
| --- | --- |
| [Harvest Mysterious Realm 1.1.4.6](https://steamcommunity.com/sharedfiles/filedetails/?id=3609964985&l=english) | A directory miss lets the original loader find Lua modules supplied at runtime. All ten affected modules loaded on both shards. Script errors remain visible. |
| [DST Animation Tween 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071&l=english) | Tween handles interpolation while R3 batches adjacent compatible draws in submission order. Compatibility rules pause R2 and legacy batching. |
| [WildRender 1.0.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3858124859&l=english) | R3 status `-2` means FrameLab has yielded rendering to WildRender. To use R3, disable the other native renderer and fully restart. RAM loading and applicable entity queries remain available. |
| Standalone Fast Loading | FrameLab yields the ZIP and transfer paths handled by the other loader. To use built-in transfers, keep one transfer provider and restart. |

A short local test covered an in-place upgrade, joining a saved world and travelling to the caves and back. Some crop animation and custom shader messages can still appear independently. Transfer times depend on shard readiness, networking and other mods. See the [test results and limitations](docs/release-1150-1120/README.md).

## Downloads and source

[Runtime checksums](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/SHA256SUMS.txt) · [46-file verification](docs/release-1150-1120/README.md) · [Source ZIP](https://github.com/dax-sg/DST-FrameLab/archive/refs/tags/win64-768999-c1.15.0-s1.12.0.zip) · [Build instructions](BUILD.md) · [Credits and notices](NOTICE.md)

The [client](client/) and [server](server/) have separate entry points, Lua scripts and tests. The [shared core](core/) manages module lifetimes and state isolation. The [loader](loading/) handles RAM prefetch, decompression and transfers. [Profiles](profiles/) describe supported builds. The [V8 maintenance guide](架构与维护.md) is in Chinese.

For bug reports, include the game and prerequisite versions, the affected client or shard, reproduction steps and the first error with nearby log lines. Remove account details, tokens, server passwords and personal file paths.
