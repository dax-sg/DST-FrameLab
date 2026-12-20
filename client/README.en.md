# FrameLab Client 1.12.0

[简体中文](README.md) · [Project](../README.en.md) · [Server guide](../server/README.en.md) · [Changelog](../CHANGELOG.en.md) · [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english) · [Runtime ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-ClientMod-768736-v1.12.0.zip)

**Author**  大雄(山哥)  |  Windows x64  |  Tested on Don't Starve Together 768736

Use this edition on your own PC to reduce loading work, improve rendering in busy bases and try faster trips between the surface and caves. It works when you join someone else's world. The host and other players do not need it. Server simulation still depends on the host.

**Required**  Install and enable the regular edition of [DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585) following its instructions. Tested with 3.7.0. It loads the unsigned `FrameLabClient.dll` from this mod's directory. Enable one copy under Client Mods, save your settings, quit the game completely and relaunch.

## Upgrading from 1.10.0

- Keep your subscription, saves and 12 existing settings. The new FrameLab status button starts on. The experimental R3 blending and stencil option starts off. Fast cave transfers and R3 keep your previous choices.
- Click **FrameLab** at the bottom right of the main menu or pause menu. Settings and status follow the game language. Chinese locales use Chinese and other locales use English. Turn pages with the arrows. Press Esc or Back to close. If you hide the button, run `c_framelab_panel()` in the local console.
- Green means active or in compatibility mode. Yellow points to a wait, a restart or a partial fallback. Red flags startup, platform or conflict issues. Open the panel for details. It samples once a second while open and stops detailed sampling when closed.

## What the six pages tell you

- **Runtime**  Compare game, host, mod metadata, script, loaded DLL and source. Look for 1.12.0 and build 11200. An entry in the game's mod index alone does not prove a plugin is running.
- **Features**  Check physics, queries, entities, loading, save reading, transfers and rendering separately. An unsupported game update can send individual features back to stock behavior.
- **Compatibility**  Look for duplicate installs, another runtime, overlapping loaders, transfer plugins, interpolation and rendering conflicts.
- **Rendering and interpolation**  Watch moving creatures in one world. Joint activity requires batches, saved draws, interpolated frames and tweened elements to rise across samples. A paused or still scene may need another sample.
- **RAM loading**  See decompression, prefetch, hits and failures. Fast joining can work with the old ZIP entry disabled. Some buffers share data, so adding all the figures overcounts memory.
- **Saves and transfers**  Check map read time, trips in each direction and the last fallback. A decoded map counts as a successful transfer only after world setup and entry notification finish. Manual reconnects do not count. Counters reset on restart.

## Joining, prefetch and cave travel

- **Fast joining and Asset prefetch | On**  After locating the Workshop folder, FrameLab reads and decompresses scripts in RAM and reuses validated mod sources, paths and translations. It prioritizes shaders and UI, then preloads atlases, textures and animations. Changed assets are checked again. No large disk cache is built.
- **Prefetch workers | 2**  Choose 1 to 8 shared workers for scripts, mods and animations. Low core counts limit concurrency. Try 1 if hosting on the same PC causes contention.
- **Prefetch memory | 256 MiB**  A 64 to 512 MiB budget for animation prefetch buffers. It shrinks under memory pressure. Other game and rendering allocations are separate.
- **Fast cave transfers | Off**  Reuses the Lua state when possible. Checks map source, settings, topology, active assets and cleanup. If a mod needs a rebuild or a check fails, the game can take its usual route. Jobs and rendering resume if you stay in the old world. Disable this option and restart if a mod or UI breaks after travel.
- **Large save support | Auto**  On a LuaJIT constant limit, retry supported maps in RAM without rewriting saves. Choose Off or Auto + details as needed. Run `c_framelab_save()` for the result. This cannot repair arbitrary corruption.
- **Loading profiler | Off**  To write diagnostic records, enable it and set `LOADPROF_OUT` to an output folder before launch. Network traffic, host readiness, resource creation and mod initialization still affect total load time.

## Rendering choices

**R1**  Reuses shader locations and reduces repeated matrix, color and bone uploads. Applicable base optimizations remain available with distant meshes disabled.

**Distant meshes (R2)**  On Vulkan, combines layers of the same animation in order. Include OB view starts at camera distance 76. Very far starts at 100. OB is optional. Special materials retain the original draw path.

**Legacy batching**  Defaults to 11 verified stock creature builds. Try Spiders only or Off if textures look wrong, then restart.

**R3 dynamic batching | Off**  Try this for crowds at close range. Combines adjacent compatible draws across entities in submission order. Cached geometry still gets the current pose, bones, tint and material. Supports checked GLES3 and older ANGLE GLES2 paths. Unknown states keep stock draws. R3 or interpolation pauses R2 and legacy batching while keeping their settings.

- **R3 blending and stencil | Experimental, off**  Requires R3. Combines equivalent states or skips draws proven to have no effect. Preserves translucent edges and stencil writes. If visuals change, turn this option off first and restart.
- **Adaptive bloom | Off**  Pauses glow under sustained load in dense, zoomed-out scenes. Auto and High refresh use 55 and 90 screen updates per second. Zoom in to restore your preference.

## Animation Tween and WildRender

**R3 alone or with interpolation**  R3 works on its own. With [DST Animation Tween 0.1.14](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071), FrameLab leaves animation interpolation to that plugin. We observed both working on the surface, in caves and after returning.

**With [WildRender](https://steamcommunity.com/sharedfiles/filedetails/?id=3858124859)**  WildRender takes over rendering. FrameLab yields R1, R2, R3, legacy batching and bloom. Compatible queries, calls, RAM loading and interpolation can still work. Requested R3 shows -2 by design. To use R3 again, disable WildRender's native plugin and fully restart. Toggling a graphics option alone leaves its DLL loaded.

## Busy worlds and troubleshooting

- Queries filter tags before checking positions, distance and validity. Initial snapshots stay intact. Entity creation is spread across frames in order. Stock physics substeps and callbacks are preserved.
- **CPU split | Off**  When hosting locally, set both this mod and [FrameLab Server](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184) to Auto (same PC). Restart both and join the same world. Check for `cpu_split=active` on both sides.
- Avoid stacking StarveJIT, another loader or another transfer plugin. Still seeing an old version? Let Steam finish, check for a local duplicate and quit completely. Returning to the menu does not reload DLLs.
- Run `c_framelab_health()` locally for diagnostics or `c_framelab()` for counters. If the mod never loaded, the button may be absent. Check enabled mods, the prerequisite and startup logs.

## Settings and defaults

| In-game label | Key | Default | Choices |
| --- | --- | --- | --- |
| Distant meshes (R2) | `SceneryMesh` | Include OB view | 1 Very far, 2 Include OB view, 0 Off |
| Legacy batching | `AnimationBatch` | Verified builds | 1 Verified builds, 2 Spiders only, 0 Off |
| Adaptive bloom | `HighViewBloom` | Off | 0 Off, 1 Auto, 2 High refresh |
| CPU split | `CpuSplit` | Off | 0 Off, 1 Auto (same PC) |
| Fast joining | `FastJoin` | On | 0 Off, 1 On |
| Fast cave transfers | `FastJump` | Off | 0 Off, 1 On |
| Asset prefetch | `FastAssets` | On | 0 Off, 1 On |
| Prefetch workers | `FastWorkers` | 2 workers | 1 1 worker, 2 2 workers, 3 3 workers, 4 4 workers, 5 5 workers, 6 6 workers, 7 7 workers, 8 8 workers |
| Prefetch memory | `FastMemory` | 256 MiB | 64 64 MiB, 128 128 MiB, 256 256 MiB, 384 384 MiB, 512 512 MiB |
| Large save support | `LargeSaveMode` | Automatic | 0 Off, 1 Automatic, 2 Auto + details |
| Loading profiler | `FastProfile` | Off | 0 Off, 1 On |
| R3 dynamic batching | `R3Batch` | Off | 0 Off, 1 On |
| R3 blending and stencil (experimental) | `R3Mask` | Off | 0 Off, 1 On |
| FrameLab status button | `StatusPanel` | On | 0 Off, 1 On |

## Manual installation and file checks

Extract the complete `FrameLabClient` folder into `mods`. Keep `modinfo.lua` and `FrameLabClient.dll` side by side. Enable either the local copy or the Workshop copy. To use a source archive, follow the [build instructions](../BUILD.md) first.

[Settings source](localmod/FrameLabClient/modinfo.lua) · [File checksums](../docs/release-1120-1100/files.json) · [Verification](../docs/release-1120-1100/README.md)

---

[Credits and licenses](../NOTICE.md)  Includes adaptations from StarveJIT by f1sherb0y and contributors (MIT). Uses DontStarveLuaJIT2 by fesily and contributors (Apache-2.0) and LuaJIT. Credits and licenses included. AI-assisted cover and icon.
