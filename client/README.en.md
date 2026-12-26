# FrameLab Client 1.15.0 | Joining, cave travel and animation rendering

[简体中文](README.md) · [Project](../README.en.md) · [Changelog](../CHANGELOG.en.md) · [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english) · [Runtime ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-ClientMod-768999-v1.15.0.zip)

Author 大雄(山哥) | Windows x64 | Tested with DST 768999 and standard DontStarveLuaJIT2 3.7.1

You can use this on your PC when joining a friend's world. FrameLab preloads assets, cuts repeated drawing work and can reuse Lua when travelling between the surface and caves. The host and other players do not need this mod. The host still sets the pace of simulation.

## Install or update

- Follow the installation instructions for the standard edition of [DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=english). Enable it, then enable FrameLab under Client Mods. The prerequisite loads the unsigned `FrameLabClient.dll` from the mod folder. Use a source you trust.
- Updating from 1.14.1 keeps your subscription and all 14 settings. After Steam finishes downloading, quit the game completely and relaunch it. Returning to the main menu leaves the previous DLL loaded. Restart after changing rendering, CPU or loading options.
- Open **FrameLab** from the main, multiplayer or pause menu. On page one, DLL / build should read 1.15.0 / 81704. The `c_framelab_health()` console output shows `dll=11500`.

**Where to start** Fast joining, asset prefetch and automatic large save support are on by default. Try Fast cave transfers for frequent trips, or R3 dynamic batching for crowded scenes. Both are opt-in and can be tested separately.

## What's new in 1.15.0

- **Harvest Mysterious Realm** Fixed missing Lua modules such as `hmrmain/hmr_stacksize_upgrade`. Mods can provide a script without a matching file. A directory miss now goes back to the original loader. Real script errors remain visible.
- **Joining and travel** All ten affected modules loaded and could be required again on the surface, in caves and on return with [Harvest Mysterious Realm 1.1.4.6](https://steamcommunity.com/sharedfiles/filedetails/?id=3609964985&l=english). If you disabled Fast joining as a workaround, enable it again and restart.
- **Animations and entities** Animation lookups spread similar keys across the cache. Spatial queries can check a second slot while retaining tag, distance, order and validity checks.
- **Standalone Fast Loading** If it handles ZIP assets and transfers, FrameLab yields those paths. Check pages two and three. To use built-in transfers, keep one transfer provider, enable the option and restart.

## Joining and travelling

- **Fast joining | On** Read Lua scripts and translations into RAM. Reuse verified Workshop paths, local mod files and ZIP indexes. Learn the read order for the current set of mods during the session. Changed files are checked again. Custom loaders, encrypted scripts and unknown formats stay with the original loader.
- **Asset prefetch | On** Asset prefetch requires Fast joining. Turn both on and restart. Prepare animations, textures and shaders early. Reuse validated decompression results. Current requests take priority and stale work can leave the queue. Caches are released on exit. No extra fast-loading DLLs or large disk cache are needed.
- **Workers and memory** The shared prefetch limit defaults to 2 workers, selectable from 1 to 8. The animation buffer budget defaults to 256 MiB, adjustable from 64 to 512 MiB. It shrinks under memory pressure. The game and other mods use additional RAM.
- **Fast cave transfers | Off** Check the mod configuration, destination map, topology and active assets. When compatible, retire the old world, tasks and callbacks and reuse Lua. Otherwise the game can rebuild normally. The destination shard must still be ready and accept the connection.
- **Large save support | Automatic** If a supported world hits the LuaJIT constant limit, retry in memory without rewriting the save. Other options are Off and Auto + details. Check `c_framelab_save()`. This cannot repair arbitrary corruption.
- **Loading profiler | Off** For diagnostics, set `LOADPROF_OUT` to a separate output folder before launch. `FrameLabLoadingStatus()` reports which loading path is active.

## Choosing a rendering mode

**R1** reduces repeated shader lookups and redundant matrix, color and bone uploads. Applicable base optimizations remain available when distant mesh merging is off.

**R2 distant meshes** combines layers of one animation in order on Vulkan. The default Include OB view starts at camera distance 76. Very far starts at 100. OB is optional. Legacy batching defaults to 11 verified stock appearances. You can select Spiders only or Off.

**R3 dynamic batching | Off** combines adjacent compatible draws across entities in submission order. It uses the current pose, bones, tint and material for each draw. Supports validated ANGLE GLES2 and GLES3 paths. Unknown states use the original draw call.

- **R3 blending and stencil | Experimental, off** Requires R3. Skips work only when the result can be preserved. If edges or masks look wrong, disable this option first and restart.
- **Adaptive bloom | Off** When zoomed out in animation-heavy scenes, pause glow during sustained load and restore it when zooming in. Auto and High refresh use thresholds of 55 and 90 screen updates per second.
- R3 works alone or with [DST Animation Tween 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071&l=english). Tween controls interpolation. Both ran together on the surface, in caves and on return. R3 or Tween pauses R2 and legacy batching without erasing your choices.
- With [WildRender 1.0.0](https://steamcommunity.com/sharedfiles/filedetails/?id=3858124859&l=english) active, FrameLab yields R1, R2, R3, legacy batching and bloom. R3 status -2 means it has yielded. Check page three for its DLL and page four for Tween. Only WildRender can confirm its own batching. Applicable queries and RAM loading remain available. Disable the other native renderer and restart to switch back.

## Crowds, hosting and diagnostics

- Spatial queries filter tags and check live positions, distance and entity validity. Joining preserves the initial snapshot and processes entity creation in ordered batches. Stock physics timing, substeps and collision callbacks remain in place.
- **CPU split | Off** Hosting and playing on one PC? Choose Auto in both this mod and [FrameLab Server](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english). Restart and join the same world. With enough physical cores, check both sides for `cpu_split=active`.
- **Status button | On** The seven pages cover runtime, features and fallbacks, compatibility, rendering and Tween, RAM loading, saves and transfers, and frame timing and recovery. They switch between Chinese and English. Use `c_framelab_panel()` even when the button is hidden.
- Page seven shows submission FPS, P50/P95/P99, the longest interval, hitches, gaps and recoveries. These readings cannot establish monitor refresh. FrameLab leaves simulation timing, VSync and interpolation clocks unchanged.
- Run `c_framelab_health()` for diagnostics and `c_framelab()` for statistics. For stale versions, check duplicate installs and the prerequisite. Avoid stacking StarveJIT. Check page three when using another loader.

## Manual installation

Extract the `FrameLabClient` folder from the runtime ZIP into the game's `mods/` directory. Check that `mods/FrameLabClient/modinfo.lua` sits next to `FrameLabClient.dll`. Install the prerequisite separately. Enable only one copy of FrameLab for this role. The [source archive requires a build](../BUILD.md).

## Configuration reference

These values come from [modinfo.lua for 1.15.0](localmod/FrameLabClient/modinfo.lua). Defaults apply to new installs and missing options. Updates preserve saved choices.

| In-game label | Key | Default | Choices |
| --- | --- | --- | --- |
| Distant meshes (R2) | `SceneryMesh` | `2` Include OB view | `1` Very far · `2` Include OB view · `0` Off |
| Legacy batching | `AnimationBatch` | `1` Verified builds | `1` Verified builds · `2` Spiders only · `0` Off |
| Adaptive bloom | `HighViewBloom` | `0` Off | `0` Off · `1` Auto · `2` High refresh |
| CPU split | `CpuSplit` | `0` Off | `0` Off · `1` Auto (same PC) |
| Fast joining | `FastJoin` | `1` On | `0` Off · `1` On |
| Fast cave transfers | `FastJump` | `0` Off | `0` Off · `1` On |
| Asset prefetch | `FastAssets` | `1` On | `0` Off · `1` On |
| Prefetch workers | `FastWorkers` | `2` workers | `1` worker · `2` workers · `3` workers · `4` workers · `5` workers · `6` workers · `7` workers · `8` workers |
| Prefetch memory | `FastMemory` | `256` MiB | `64` MiB · `128` MiB · `256` MiB · `384` MiB · `512` MiB |
| Large save support | `LargeSaveMode` | `1` Automatic | `0` Off · `1` Automatic · `2` Auto + details |
| Loading profiler | `FastProfile` | `0` Off | `0` Off · `1` On |
| R3 dynamic batching | `R3Batch` | `0` Off | `0` Off · `1` On |
| R3 blending and stencil (experimental) | `R3Mask` | `0` Off | `0` Off · `1` On |
| FrameLab status button | `StatusPanel` | `1` On | `0` Off · `1` On |

## Credits

Includes adaptations from StarveJIT by f1sherb0y and contributors (MIT). Uses DontStarveLuaJIT2 by fesily and contributors (Apache-2.0) and LuaJIT. Licenses and credits are included. AI-assisted cover and icon.

[Build](../BUILD.md) · [Release checks](../docs/release-1150-1120/README.md) · [Notices and corrections](../NOTICE.md)
