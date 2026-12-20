# FrameLab changelog

[简体中文](CHANGELOG.md) · [Project](README.en.md) · [Client settings](client/README.en.md) · [Server settings](server/README.en.md)

**Author · 大雄(山哥)**

## 2026-12-20 · Client 1.12.0 / Server 1.10.0

Windows x64 · DST 768736 · DontStarveLuaJIT2 3.7.0

[Client settings](client/README.en.md) · [Server settings](server/README.en.md) · [Downloads and verification](docs/release-1120-1100/README.md)

### FrameLab Client 1.12.0 (11200) · Upgrading from Workshop 1.10.0

- Open FrameLab at the bottom right of the main or pause menu, or run `c_framelab_panel()` locally. Six pages cover runtime, feature fallbacks, compatibility, rendering and interpolation, RAM loading, saves and transfers. Chinese locales use Chinese and other locales use English. Closing the panel stops detailed sampling.
- Compare metadata, scripts and the actual DLL build. Look for stale copies, missing host responses, pending restarts and loader conflicts. Run `c_framelab_health()` for local diagnostics. Unsupported features can fall back individually after game updates.
- R3 adds a checked ANGLE GLES2 path and geometry reuse. The optional blending and stencil experiment handles only verified states. Rendering reconnects across world changes and leaves interpolation to the tween plugin.
- R3 and Workshop DST Animation Tween 0.1.14 were active together on the surface, in caves and after returning. When WildRender takes over, R3 yields and shows -2. Disable WildRender's native plugin and restart fully to restore R3.
- Fast transfers check map source, settings, assets and topology. Only completed world setup and entry notifications count as success. Fallback reasons are visible. Improved large map validation, stale entity and light handling. RAM loading and stock physics precision remain intact.

All 12 existing options are retained. The new status button defaults on and the R3 blending and stencil experiment defaults off. Fresh installs enable fast joining and prefetch, with R3 and fast transfers off. Fully quit and relaunch after the update. No need to resubscribe.

### FrameLab Server 1.10.0 (11000) · Upgrading from Workshop 1.8.0

- Run `c_framelab_health()` or `c_framelab_shard()` separately on Master and Caves. Five groups cover runtime, feature fallbacks, compatibility, RAM loading, saves and transfers. Each shard reports its own data in Chinese or English. Joining players need no client component.
- Compare the game, host, metadata, scripts and the loaded DLL. Check for stale copies, missing host responses, pending restarts and loader conflicts. Look for 1.10.0 and build 11000. Native optimizations run only where checks pass after game updates.
- Improved validation of large surface maps, caves and prefab groups. On a LuaJIT constant limit, recovery retries supported data in RAM. Check `c_framelab_save()` for the latest read. World initialization still follows successful decoding. The save format is unchanged.
- Strengthened entity generation, GUID, component ownership, stale light and rotation checks. Collider updates validate dimensions and callbacks. Stock physics steps, substeps, contacts and AI decision order are preserved.
- Separate the old decompression entry, fast loading, prefetch hits and failures. Check physics, queries, entities, save reading and AI individually. No large disk cache is created.

All four existing settings are retained. Fast loading and automatic large save recovery default on. CPU split and loading profiles default off. Back up the world, let downloads finish and restart both shards. The six-page graphical panel and fast cave transfers belong to FrameLab Client.

### Validation scope

Two offline runs covered WildRender and R3 separately, both with Workshop DST Animation Tween 0.1.14. Four transfers between the surface and ordinary caves finished with no fallback and no skipped physics substeps. Large saves were checked separately offline. Public multiplayer, every third-party mod combination and long sessions were outside these tests.

## 2026-12-18 · Client 1.10.0 / Server 1.8.0

Windows x64 · DST 768513 · DontStarveLuaJIT2 3.7.0 standard

Workshop subscribers are upgrading from client 1.9.0 and server 1.7.1. The previous GitHub release was client 1.5.3 and server 1.4.3. The cumulative changes for GitHub users follow the new features and fixes.

### Large save support on both sides

- `LargeSaveMode` defaults to `1`. Choose `0` to disable recovery, `1` for automatic recovery or `2` for recovery with detailed logs. DST tries its normal sandbox first. Only the LuaJIT compiler error for the 65,536-constant limit in a single function enables the recovery path.
- The [shared reader](loading/scripts/framelab_world.lua) handles surface and cave maps, sections and prefab groups on the server, plus network maps during joining and transfers on the client. It reconstructs supported tables in RAM and leaves the save format, write path and VM intact.
- Unsupported structures, invalid references, extra statements, truncated input, bytecode or exceeded limits retain the original failure. Each input text is limited to 128 MiB. Recovery cannot repair arbitrary damaged saves.
- Inspect `c_framelab_save()`, `FrameLabSaveStatus()` or `FrameLabSnapshot().saves`. Transfer diagnostics distinguish the current map result, input size, elapsed time and fallbacks from previous reads.

### Client 1.10.0 · native build 11000

- Includes the 1.9.1 fixes. Adaptive bloom now samples animation load independently when R3 or Animation Tween uses the rendering path. Zooming back in restores bloom.
- When a failed transfer leaves the original world active, CPU splitting, rendering, bloom and sampling tasks resume where applicable. Tasks stay with their original world.
- Existing settings remain valid. R3 and fast transfers default to off. Check `FrameLabCompatibility().restart_options` for changes waiting on a restart.

### Server 1.8.0 · native build 10800

- Includes the 1.7.2 fixes. The server spreads out short delays. Under sustained load, it can catch up by one additional fixed step per call, within the stock four-step cap. Pause, reset and speed changes clear pending time.
- Separate counters report pending time, stock capping, reset time and extra discarded time. Physics substeps, AI order and per-shard configuration are preserved. Restart both surface and cave shards.

### Cumulative changes since client 1.5.3 and server 1.4.3

| Area | Changes |
| --- | --- |
| Early loading | Supports Workshop and local installations. Prefetches scripts and reuses translations and validated source. Each mod builds its own DLL without the three original standalone loading DLLs. |
| Client loading | Adds texture, atlas, shader and animation prefetch with configurable worker and memory budgets. Fast joining is on by default. Optional fast transfers reuse compatible Lua states and allow a full rebuild when necessary. |
| Rendering | Adds cross-entity R3 batching, adaptive bloom and diagnostics. R3 suspends R2 and legacy batching. Animation Tween retains its drawing entry point. |
| Simulation and packets | Improves spatial queries, tag filters, collision candidates, AI queues and Lua calls. Preserves fallbacks for followers, teleports and custom wake callbacks. The client can resume ordered packet processing after deferred physics within the same frame budget. |
| Local hosting | Optional CPU splitting pairs the two processes in the same world and restores affinity on exit. Off by default. |
| Compatibility | Targets DST 768513. Yields transfers to Fast Loading 1.3.1 when appropriate. Mod details and settings follow the game language in Chinese or English. |
| Packaging | Updates the author to 大雄(山哥), preserves third-party notices, and provides bilingual guides, shared build tools, runtime hashes and verification notes. |

### Updating and verification

Keep the same Workshop subscriptions. Back up the world, disable duplicates and completely restart the relevant processes. Check `c_framelab()` for the script and native versions.

All 40 rebuilt runtime files matched the verified Workshop files. An isolated large-save round trip recorded zero transfer fallbacks and zero skipped physics substeps. The D3D11 live test of R3 with Workshop Animation Tween 0.1.14 used client 1.9.1. Both options were off during the large-save session.

[Verification](docs/release-1100-180/README.md) · [Large-save test](验证记录.md) · [Client Workshop changes](https://steamcommunity.com/sharedfiles/filedetails/changelog/3856217180?l=english) · [Server Workshop changes](https://steamcommunity.com/sharedfiles/filedetails/changelog/3856217184?l=english)

## Previous GitHub releases

- [1.5.3 / 1.4.3](docs/release-153-143/README.md) · R1, distant Vulkan R2, motion and entity removal fixes.
- [1.5.2 / 1.4.2](docs/compatibility-152-142/README.md) · Startup compatibility and error `-53`.
- [1.5.1 / 1.4.1](docs/findentities-151-141/README.md) · Duplicate tags and target order.
- [1.5.0 / 1.4.0](docs/workshop-20261215/README.md) · Historical Workshop benchmarks, charts and CSV files. The results apply to their original workloads and versions.
