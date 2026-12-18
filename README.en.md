# FrameLab for Don't Starve Together

[简体中文](README.md) · [Client guide](client/README.en.md) · [Server guide](server/README.en.md) · [Changelog](CHANGELOG.en.md) · [Build](BUILD.md) · [Verification](docs/release-1100-180/README.md)

**Author · 大雄(山哥)**　|　Windows x64　|　Tested on DST 768513 with [DontStarveLuaJIT2 3.7.0 standard](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=english)

Use the client mod when joining other worlds. Use the server mod on the host or dedicated shards to optimize world simulation. You can run both when hosting and playing on the same PC.

| Version | Where to enable it | Main features | Install |
| --- | --- | --- | --- |
| [Client 1.10.0](client/README.en.md) | Client Mods on your PC | RAM prefetch, fast joining and cave transfers, R1 / R2 / R3 rendering, packet pacing | [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english) |
| [Server 1.8.0](server/README.en.md) | The host or each dedicated shard | Large save recovery, physics, spatial queries, AI and network sync | [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english) |

**[Download for DST 768513](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768513-c1.10.0-s1.8.0)**　[Client ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-ClientMod-768513-v1.10.0.zip) · [Server ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-WorldMod-768513-v1.8.0.zip) · [Both mods](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-Win64-768513-World1.8.0-Client1.10.0.zip) · [SHA-256](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/SHA256SUMS.txt)

## Install or update

1. Install and enable the standard edition of **DontStarveLuaJIT2** wherever FrameLab will run. It loads an unsigned native DLL from each mod folder. Use trusted distributions and keep the whole folder together. Leave `bin64` alone.
2. Existing subscribers can wait for Steam to finish updating. For manual installation, extract the appropriate runtime ZIP above into `mods`. Look for `FrameLabClient/modinfo.lua` or `FrameLab/modinfo.lua`. To build from the Source code archive, follow the [build guide](BUILD.md).
3. Enable only one copy per role. Disable earlier standalone loaders, duplicate FrameLab packages and StarveJIT. Back up the world first, then enable the server mod on the surface and cave shards. Players can join without installing the server mod. See the [dedicated server example](server/README.en.md#windows-dedicated-server-setup).
4. Keep your existing settings, then fully restart the game and affected shards. Returning to the menu may leave the previous DLL loaded. Locale codes `zh`, `zhr` and `zht` select Chinese. All other locales select English.

## Choosing settings

| Situation | What to try | What to check |
| --- | --- | --- |
| Joining a world | Keep fast joining and asset prefetch enabled. The default is two workers and a 256 MiB animation buffer budget. | `print(FrameLabLoadingStatus())` reports `join=1` when script loading is active. |
| Frequent cave transfers | Enable fast transfers on the client and restart. Mods that need a fresh Lua state can request a normal transfer. | `DSTFastJump.Diagnostics()` reports successful transfers, map reads and fallbacks. |
| Very large cave saves | Keep automatic recovery on both sides and enable it on each shard. | `c_framelab_save()` distinguishes normal reads, recoveries and failures. |
| Distant or crowded scenes | Start with R2. To try R3 across entities, select Vulkan or D3D11 in the prerequisite, enable R3 and restart. | In `c_framelab()`, R3 `status=3` indicates a successful batch. Check whether `saved` continues to rise. |
| Hosting and playing on one PC | Optionally enable CPU splitting on both sides. | Both processes in the same world must report `cpu_split=active`. |

See all [12 client settings](client/README.en.md#configuration-keys-and-defaults) and [4 server settings](server/README.en.md#configuration-keys-and-defaults). Fast transfers, R3, adaptive bloom, CPU splitting and the profiler are off by default. Check `FrameLabCompatibility().restart_options` for settings pending a restart.

## What's included

- **Large saves.** DST tries its own reader first. If LuaJIT reports the 65,536-constant limit for a single function, FrameLab can reconstruct supported world tables in RAM. The shared reader handles surface and cave data, sections, prefab groups and network maps. Unsupported, damaged or over-budget inputs retain the original error. The reader leaves the VM, save format and write path intact.
- **Rendering.** R1 reduces repeated setup. R2 merges layers of the same animation in distant Vulkan views. R3 groups compatible consecutive layers across entities, suspending R2 and legacy batching. The optional [DST Animation Tween](https://steamcommunity.com/sharedfiles/filedetails/?id=3844633071&l=english) handles interpolation.
- **Server load.** FrameLab reduces collision candidates, redundant queries and repeated AI work. Simulation catch-up uses stock fixed steps and preserves physics substeps and behavior order. Heavy worlds may still run below 30 TPS. Check `skipped` for missed physics substeps.
- **Compatibility.** When Fast Loading 1.3.1 controls transfers or its settings cannot be read, FrameLab yields the transfer path and retains RAM prefetch. Adaptive bloom can measure load with R3 or Tween active. Unknown layouts after a game update can disable individual native features.

## What was verified

Run `c_framelab()` in a world. Expect `1.10.0 / 11000` on the client and `1.8.0 / 10800` on the server. Compare the script version and native build in the running process if the menu still shows older metadata.

An isolated session on DST 768513 completed both directions between surface and caves with zero transfer fallbacks and zero skipped physics substeps in all three processes. Structured data added to a new cave map deliberately triggered the compiler limit. The [test report](验证记录.md) describes the data and timings. These measurements do not predict a speedup for every world.

The D3D11 live test with Workshop Animation Tween 0.1.14 used client 1.9.1 and LuaJIT2 3.6.1. This release passed offline controller tests. The large-save session ran with R3 and Tween disabled. See the [R3 notes](R3渲染说明.md).

## Source and credits

[Client](client/src/) · [Server](server/src/) · [Shared loading](loading/) · [Save reader](loading/scripts/framelab_world.lua) · [Transfers](loading/scripts/fastjump.lua) · [Checksums](docs/release-1100-180/SHA256SUMS.txt) · [Previous benchmarks](docs/workshop-20261215/README.md)

FrameLab is maintained by 大雄(山哥). Parts of the engine optimizations are adapted from StarveJIT. The runtime uses DontStarveLuaJIT2. See [third-party notices and licenses](NOTICE.md) for attribution. FrameLab is independent of Klei and the upstream projects.
