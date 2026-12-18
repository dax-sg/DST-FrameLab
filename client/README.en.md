# FrameLab Client 1.10.0

[简体中文](README.md) · [Project](../README.en.md) · [Changelog](../CHANGELOG.en.md) · [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english) · [Download ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-ClientMod-768513-v1.10.0.zip)

**Author** · 大雄(山哥)

Improve loading, rendering and packets in busy worlds. Other players do not need this mod. Simulation speed depends on the host.

**Windows 64-bit** · Tested on DST 768513 with [DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585) 3.7.0 standard. Enable the prerequisite, enable FrameLab under Client Mods and restart fully. LuaJIT2 loads the unsigned `FrameLabClient.dll` from the mod folder.

## Where to start

- **Joining a server** · Start with the defaults. Fast joining and asset prefetch are on.
- **Large bases and crowds** · Select Vulkan in LuaJIT2. Keep R2 for distant views. If nearby crowds are also expensive to draw, try R3 and compare the same scene after restarting.
- **Frequent cave trips** · Try fast transfers. If a mod or the HUD stops working after a switch, turn transfers off and restart. Fast joining can stay on.

Mod details and settings follow the game language. English is the fallback.

## Loading and cave transfers

- **Fast joining (FastJoin) · On** · Preload scripts once LuaJIT2 confirms the Workshop path. Files can be read before the archive is ready. Changes to files or the mod list trigger new checks.
- **Asset prefetch (FastAssets) · On** · With FastJoin, shaders and UI assets come first. Later reads follow the order learned this session. Animation ZIPs can be unpacked early. Texture buffers can be reused. Shader reuse requires matching inputs, macros and dependencies.
- **Prefetch workers (FastWorkers) · 2** · Use 1–8 workers for scripts, mods and animations. Try 1 if hosting. Core count can limit concurrency.
- **Prefetch memory (FastMemory) · 256 MiB** · Choose 64, 128, 256, 384 or 512 MiB for animation buffers. This budget shrinks under memory pressure. Other allocations are separate.
- **Fast cave transfers (FastJump) · Off** · Reuse Lua between surface and caves when compatible. Networking and world setup still take time. A mod can require a full reload. Tasks resume if a transfer fails in the old world.
- **Large save support · Automatic** · If a function exceeds 65,536 constants during a join or cave transfer, FrameLab can recover supported maps in RAM. Options include Off and Auto + details. Use `c_framelab_save()` for read results. With fast transfers enabled, `DSTFastJump.Diagnostics()` shows map read time and fallbacks.
- **Loading profiler (FastProfile) · Off** · Writes diagnostics only when enabled with an output directory set in LOADPROF_OUT before launch. Loading caches stay in RAM until exit.

## Rendering options

**R1** caches shader parameter locations, avoids redundant matrix and color changes, speeds up transforms and skips bloom outside the relevant area. Compatible animation paths upload only the bone data needed for the current frame. R1 also works without R2.

**Distant meshes (SceneryMesh) · R2** combines compatible layers of one animation in draw order on Vulkan. The default mode starts at camera distance 76, including the first OB high view. The farther preset starts at 100. OB is optional. Special materials use the normal renderer. Asset changes invalidate old meshes and idle entries are reclaimed.

**Legacy batching (AnimationBatch)** checks 11 stock builds by default, including spiders, bees, frogs, butterflies, bats, smallbirds, pengulls, swimming hounds and pigs. Options include spiders only or off. Entities still draw separately. Disable this option if a skin looks slightly different.

**R3 dynamic batching (R3Batch) · Off** combines consecutive compatible layers across entities while preserving pose and draw order. It handles multiple atlases and materials, equipment, tint, bones and bloom. Fully transparent layers are skipped only when safe. Unsupported draws return to the game.

- R3 supports Vulkan and D3D11. Auto may pick OpenGL ES 2.0, where missing features cause a fallback. Avoid stacking batch renderers.
- R3 suspends R2, legacy batching and bone trimming. Settings are kept. For visual glitches, disable R3 and restart.
- A previous 252-frame test on 768513 with 160 animated instances saved 948,372 draw submissions. Both modes remained near 60 FPS.

**Adaptive bloom (HighViewBloom) · Off** temporarily pauses glow during sustained heavy load with a high camera and many animations. Auto and high-refresh modes use thresholds of 55 and 90 screen updates per second. Zooming in restores glow and your saved preference stays intact. Works alongside R3 and Tween.

## Crowded areas

- **Spatial queries** skip cells that cannot contain a match, then check current positions, full tag conditions and distances. Duplicate tags and near ties retain the game's selection rules.
- **Packet processing** keeps the initial world snapshot intact. After joining, entity creation uses an ordered queue with a default budget of about 5 ms per frame. Physics objects wake in batches. One large packet can exceed the budget and some objects may appear slightly later.
- **Entity updates and sync** speed up GUID lookups and skip idle pools, invalid objects and redundant network writes. Stock physics substeps are preserved. Special follower, teleport and wake callbacks use game logic.
- **LuaJIT and memory** streamline common engine calls. FrameLab requests room for 16,384 traces and 32 MiB of machine code. Mods sharing that Lua state may use more memory. See NOTICE.txt for an optional client-only low-memory launch setting.

## Compatibility and local hosting

**DST Animation Tween** is optional. R3 and [Workshop Tween 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071) were tested together on client 1.9.1 using D3D11. Enabling Tween reserves the animation entry point and pauses R2, legacy batching and bone trimming. Subscribing alone has no effect.

**Other loaders** · Disable older copies, standalone loaders and StarveJIT. No extra loading DLLs are needed. If Fast Loading 1.3.1 has cross-world transfers enabled or its setting cannot be read, FrameLab yields transfers for that session and keeps RAM prefetch.

**CPU split (CpuSplit) · Off** · Set both this mod and [FrameLab Server](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184) to automatic on the same PC and restart. Enter the same world. Both processes must report `cpu_split=active` to confirm separate physical cores.

## Check the local console in a world

- **`c_framelab()`** · Check `version=1.10.0` and `native_build=11000`. Run it again for draw, packet, query and memory stats. R3 `status=3` confirms a successful batch. Watch saved grow to confirm ongoing use.
- `FrameLabCompatibility().restart_options` lists pending native changes. Quit and relaunch after changing R3 or loading settings.
- **`print(FrameLabLoadingStatus())`** · `join=1` means the script loader is active. `jump=1` means the transfer hook is installed.
- **`print(FrameLabTweenStatus())`** · active means the tween mod reports enabled. no-api means it was detected without a working status interface.
- **`c_framelab_sample(10)`** · Sample ten seconds of update intervals, including P99, the longest gap and counts over 50 ms.

Restart fully after native changes. Returning to the menu leaves the DLL loaded.

## Configuration keys and defaults

| Option | Key | Default value |
| --- | --- | ---: |
| Distant meshes (R2) | `SceneryMesh` | `2` |
| Legacy batching | `AnimationBatch` | `1` |
| Adaptive bloom | `HighViewBloom` | `0` |
| CPU split | `CpuSplit` | `0` |
| Fast joining | `FastJoin` | `1` |
| Fast cave transfers | `FastJump` | `0` |
| Asset prefetch | `FastAssets` | `1` |
| Prefetch workers | `FastWorkers` | `2` |
| Prefetch memory | `FastMemory` | `256` |
| Large save support | `LargeSaveMode` | `1` |
| Loading profiler | `FastProfile` | `0` |
| R3 dynamic batching | `R3Batch` | `0` |

[Option definitions](localmod/FrameLabClient/modinfo.lua) · [CPU split](CPU分核.md) · [Build](../BUILD.md) · [Verification](../docs/release-1100-180/README.md) · [R3](../R3渲染说明.md)

## Credits

[Project and past releases](https://github.com/dax-sg/DST-FrameLab/releases) · Includes work adapted from StarveJIT by f1sherb0y and contributors (MIT). Uses DontStarveLuaJIT2 by fesily and contributors (Apache-2.0) and LuaJIT. Credits and licenses included. Cover and icon made with AI assistance.

[Third-party notices](../NOTICE.md)
