# FrameLab Server 1.10.0 for hosts and dedicated servers

[简体中文](README.md) · [Project](../README.en.md) · [Client guide](../client/README.en.md) · [Changelog](../CHANGELOG.en.md) · [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english) · [Runtime ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768736-c1.12.0-s1.10.0/FrameLab-WorldMod-768736-v1.10.0.zip)

**Author**  大雄(山哥)  |  Windows x64  |  Tested on Don't Starve Together 768736

Reduce repeated work in loading, collisions, spatial queries, creature AI and network replication. Players joining your world do not need this mod.

**Required**  Install and enable the regular edition of [DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585) on the host or dedicated server. Follow its setup instructions and keep server LuaJIT enabled. Tested with 3.7.0. The host loads the unsigned `FrameLabWorld.dll` from the mod directory.

## Upgrading from 1.8.0

- Keep your subscription, four existing settings and save format. Back up the world before updating. Let downloads finish, save settings and restart both the surface and cave processes.
- This release supports build 768736 and adds diagnostics on each shard. FrameLab checks the executable and role before installing native features. When a game update changes a required function, affected features can fall back individually.
- Added checks for entity creation and removal, stale light and rotation reads, collider size changes and large map reads.
- Use [FrameLab Client](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180) for local joining, cave transfers, rendering and the six-page graphical panel. Each edition works independently. Servers provide five groups of local console diagnostics and do not require a client component.

## Check the surface and caves separately

Use the server console. On a dedicated server run `c_framelab_health()` or `c_framelab_shard()` in both **Master** and **Caves**. Each process reports its own data.

- **Runtime**  Look for 1.10.0, DLL build 11000, the game and LuaJIT2 versions and the loaded source. Check whether the mod is indexed, enabled, responding and running native code. If an old version appears, check the server's Workshop copy and any local duplicates.
- **Features**  Check physics, queries, entities, AI, loading and save reading individually. An unknown game build may keep stock behavior. Restart the affected process if a setting is pending.
- **Compatibility**  Check duplicate copies, other runtimes and independent loading plugins. Avoid combining this edition with StarveJIT, an older server copy or another fast loader.
- **RAM loading**  Check prefetch, decompression, hits and failures. The old decompression entry and fast loading are reported separately. Some figures include shared memory. A dash means a reading is unavailable.
- **Saves and transfers**  Check the latest read result and elapsed time on this shard. World setup still needs to finish after decoding. Fast cave transfers are controlled by each client.

**Language**  Mod settings and diagnostics follow the local language. Chinese locales show Chinese and other locales use English. Use the console of the affected shard for remote diagnostics.

## How to choose the four settings

- **Fast loading | On**  Each shard preloads and decompresses script packages in RAM, prioritizing requested files. Reuses validated mod sources, translations, paths and indexes. Changes trigger new checks. Unsupported formats and custom loaders can use the game's original path.
- **Large save support | Automatic**  Only a LuaJIT per-function limit of 65,536 constants triggers a retry for supported surface maps, caves and prefab groups. Choose Off, Automatic or Auto + details. Recovery works in memory and never rewrites saves. It cannot fix arbitrary corruption.
- **CPU split | Off**  Hosting and playing on one PC? Choose Auto (same PC) on both editions, restart and join the same world. Separate physical cores are used when affinity and core count allow. Look for `cpu_split=active` on both sides.
- **Loading profiler | Off**  For diagnostic records, enable the setting and specify a separate `LOADPROF_OUT` folder for each process before launch. Loading caches stay in memory and disappear on exit. No large disk cache is built. Normal game saves and logs continue.

**Very large caves**  Run `c_framelab_save()` for the last parse. Detailed mode logs byte counts, elapsed time and results without save contents. A recovered or decoded result means basic structure checks passed. Older formats may still need a game upgrade. Unsupported data retains the original error handling.

## Collisions, precision and simulation time

- **Collision filtering**  A dynamic bounding volume tree excludes distant objects while preserving pair order and touching boundaries. Deep trees use the stock traversal. Removing an object only clears the pairs that involve it.
- **Physics updates**  Reduce repeated damping, motion and contact prediction, inertia and island sorting work. Validate sphere, capsule and cylinder dimensions and component ownership before updates. Keep game callbacks.
- **Precision**  `BulletStepMode=0` by default. Retains stock step length, substep budget, contacts, constraint solving and collision callbacks. Check any custom `framelab.ini` left over from an older installation.
- **World time**  Spreads a short backlog across later ticks at normal speed. Under sustained load it can catch up by at most one extra step per update within the game's cap. Pause, reset and speed changes follow the game. Heavy worlds can still run below 30 TPS.

## Entities, creature behavior and replication

- **Spatial queries**  `FindEntities` and registered queries check grid tags first. Dense cells are filtered in groups of 64 in original order, then live positions, tags and validity are checked. Result limits, duplicate conditions and near ties retain stock handling.
- **Entity lifetime**  Faster GUID lookups check generations and component ownership. Skip idle pools and invalid entities. Special following, teleport and wake callbacks stay with the game. Creation errors are preserved to avoid duplicate spawns.
- **AI**  For recognized rabbit feeding and spider threat checks, exclude only clear misses. Lua evaluates potential hits and mod callbacks. Behavior trees write changed states in order. Custom `SaveStatus`, complex trees and trees over 192 nodes keep stock processing. AI frequency and decision order stay intact.
- **Networking**  Reuse bitstreams, avoid unchanged replication work and filter by visibility while preserving protocol, RPC channels and update frequency.

## Windows dedicated server example

Add missing downloads in `mods/dedicated_server_mods_setup.lua`.

```lua
ServerModSetup("3444078585")
ServerModSetup("3856217184")
```

Merge these entries into the returned table in each shard's `modoverrides.lua`. Keep existing `configuration_options` and avoid duplicate keys.

```lua
["workshop-3444078585"] = { enabled = true },
["workshop-3856217184"] = { enabled = true },
```

Restart both shards. Run `c_framelab()` twice about 10 seconds apart. TPS is the tick rate. `Bullet_ms/tick` measures physics cost. skipped counts skipped physics substeps and `deferred_ms` shows pending time. Check queries, tree_walks and BrainQueue for activity. Include versions, shard name and relevant errors in reports.

## Settings and defaults

| In-game label | Key | Default | Choices |
| --- | --- | --- | --- |
| CPU split | `CpuSplit` | Off | 0 Off, 1 Auto (same PC) |
| Fast loading | `FastJoin` | On | 0 Off, 1 On |
| Large save support | `LargeSaveMode` | Automatic | 0 Off, 1 Automatic, 2 Auto + details |
| Loading profiler | `FastProfile` | Off | 0 Off, 1 On |

## Manual installation and file checks

Extract the complete `FrameLab` folder into `mods`. Keep `modinfo.lua` and `FrameLabWorld.dll` side by side. Enable either the local copy or the Workshop copy. To use a source archive, follow the [build instructions](../BUILD.md) first.

The setup examples above use Workshop IDs. For a local server install, keep the prerequisite settings and use `["FrameLab"] = { enabled = true },` for this folder. Do not also enable `workshop-3856217184`.

[Settings source](localmod/FrameLab/modinfo.lua) · [File checksums](../docs/release-1120-1100/files.json) · [Verification](../docs/release-1120-1100/README.md)

---

[Credits and licenses](../NOTICE.md)  Includes adaptations from StarveJIT by f1sherb0y and contributors (MIT). Uses DontStarveLuaJIT2 by fesily and contributors (Apache-2.0) and LuaJIT. Collision traversal references Bullet 3.25. Credits and licenses included. AI-assisted cover and icon.
