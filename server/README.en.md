# FrameLab Server 1.8.0

[简体中文](README.md) · [Project](../README.en.md) · [Changelog](../CHANGELOG.en.md) · [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english) · [Download ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768513-c1.10.0-s1.8.0/FrameLab-WorldMod-768513-v1.8.0.zip)

**Author** · 大雄(山哥)

Optimize loading, collisions, searches, AI and network sync for crowded or heavily modded worlds. Only the host or server needs this mod.

**Windows 64-bit** · Tested on DST 768513 with [DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585) 3.7.0 standard. Enable it on the host or server. Turn off “Disable JIT on Server”. LuaJIT2 loads the unsigned `FrameLabWorld.dll` from the mod folder. Settings follow the game language.

## Which version do I need?

- **Hosting in game** · Back up the save. Enable this mod in the world's server mod list, save your settings and restart the game and world.
- **Dedicated server** · The surface and caves run separately. Enable the mod on each shard you want to optimize. See the example below.
- **Joining another server** · For local graphics, joining and cave transfers, see [FrameLab Client](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180). The server mod leaves player rendering and fast transfers to the client.

## Four settings

- **Fast loading (FastJoin) · On** · After LuaJIT2 confirms the Workshop path, each shard preloads scripts in RAM. Files can be read before the archive is ready. No extra loading DLLs are required.
- **Large save support · Automatic** · When a world map or prefab group hits the limit of 65,536 constants per function, recover supported tables in RAM. Unrecognized input keeps the original error. Saves are never rewritten. Select Off or Auto + details if needed. Check `c_framelab_save()` on each shard for size, time and result.
- **CPU split (CpuSplit) · Off** · If you host and play on the same PC, set both mods to Auto and restart. In the same world, they try to use separate physical cores. Existing CPU restrictions, too few cores or a missing partner can prevent this. Leave it off on a server-only PC.
- **Loading profiler (FastProfile) · Off** · Extra diagnostic output requires both this setting and a folder specified in LOADPROF_OUT before launch.

**RAM cache** · Reuse scripts, translations and paths until exit. Prefetch follows local access order. File and mod changes trigger checks. Custom and encrypted loaders stay with the game. Normal saves and logs still work.

## Bullet physics and collisions

- **Finding possible collisions** · A dynamic bounding box tree rules out distant objects. Candidate pairs keep their original order. Touching bounds still count as overlapping. Deep trees fall back to the original algorithm.
- **Moving or removing objects** · Clean up only the collision pairs attached to a removed body. Update collision groups and masks in place when safe. Avoid syncing confirmed stationary bodies twice.
- **Motion** · Reduce repeated work in damping, motion and contact prediction, inertia updates and sorting connected bodies. Reuse common sizes of physics memory blocks.
- **Accuracy** · The default BulletStepMode=0 keeps stock substeps, step size, contact points and constraints. It preserves the substep budget during fast-forward and backlogs. Check any older framelab.ini for overrides.

## What happens after a slow tick?

At 30 ticks per second (TPS), a world tick takes about 33.3 ms. FramePacing spreads catch-up work across later updates to reduce repeat stalls.

- At normal speed, short spikes are smoothed one tick at a time. Pauses, resets and speed changes keep the game's behavior.
- Under sustained load the game can process the current input and repay at most one extra tick per call, within the stock cap. Heavy stalls can still slow the world. A steady 30 TPS is not guaranteed.

DST Animation Tween is optional on clients and unnecessary on servers.

## Crowded areas and nearby searches

- **Spatial queries** · FindEntities and registered searches use tag summaries to skip a grid cell only when a match is impossible. A confirmed empty search can return a fresh empty table immediately.
- **Groups of 64** · In dense cells, filter required and alternative tags in the original order. Check each remaining entity's live position, full tag conditions and validity.
- **Tags and ordering** · Speed up short tag checks, multi-tag filters and large result sets. Keep count limits and let the game resolve tied or nearly equal distances. Duplicate required tags retain their original meaning.
- **Entity updates** · Speed up GUID lookups and skip idle component pools and invalid entities. Follower, teleport, scale and custom wake callbacks use game logic. Spawning errors go to the original handler without a second attempt.

## Creature AI, Lua and network sync

- **Rabbit food and spider threats** · For recognized stock logic, skip only candidates that cannot qualify. Lua takes over at the first potential match or callback into another mod.
- **Behavior trees and updates** · Write only changed states in the original order. Custom SaveStatus methods, complex trees and trees over 192 nodes use the original code. Queues respect current membership, validity and sleep state. AI timing, decision order and callbacks are preserved.
- **Engine calls** · Streamline entity, map, tag and pathfinding calls. FrameLab requests space for 16,384 LuaJIT traces and 32 MiB of machine code. This can increase memory use for mods sharing the same Lua state.
- **Replication** · Reuse bit streams, skip unchanged data and repeated string assignments, filter by visibility and reduce cleanup after serialization. Keep the protocol, RPC channels and send rate.

## Windows dedicated server setup

Add missing downloads to `mods/dedicated_server_mods_setup.lua`.

```lua
ServerModSetup("3444078585")
ServerModSetup("3856217184")
```

Merge these entries into each shard’s `modoverrides.lua`. Keep existing options and other mods.

```lua
["workshop-3444078585"] = { enabled = true },
["workshop-3856217184"] = { enabled = true },
```

Restart the affected shards. Avoid StarveJIT, standalone loaders or duplicate copies. Keep client-only low-memory launch options off dedicated servers.

## Check a running shard

Run **`c_framelab()`** in the shard's server console twice, about 10 seconds apart.

- Look for `version=1.8.0`, `native_build=10800` and `jit=true`. At startup, `state=1` and a positive sites count confirm that native optimizations loaded.
- `FrameLabCompatibility().restart_options` lists pending native changes. Restart each affected shard after changing loader settings.
- TPS measures world ticks per second. Bullet_ms/tick measures physics time. skipped counts skipped substeps. deferred_ms is pending catch-up time and lost_ms measures extra time discarded by FrameLab. stock_capped_ms measures time beyond the stock cap and reset_ms records debt cleared at reset.
- queries and tree_walks track spatial searches and collision traversal. Check food_rejects, spider_rejects and BrainQueue for AI activity. Both sides must report `cpu_split=active` to confirm CPU splitting.
- **`print(FrameLabLoadingStatus())`** · `join=1` means the script loader is active. Servers normally report `early=0` because that field tracks a client callback.

When reporting a problem, include the game and LuaJIT2 versions, shard and relevant FrameLab log lines.

## Configuration keys and defaults

| Option | Key | Default value |
| --- | --- | ---: |
| CPU split | `CpuSplit` | `0` |
| Fast loading | `FastJoin` | `1` |
| Large save support | `LargeSaveMode` | `1` |
| Loading profiler | `FastProfile` | `0` |

[Option definitions](localmod/FrameLab/modinfo.lua) · [CPU split](CPU分核.md) · [Build](../BUILD.md) · [Verification](../docs/release-1100-180/README.md)

## Credits

[Project and past releases](https://github.com/dax-sg/DST-FrameLab/releases) · Includes work adapted from StarveJIT by f1sherb0y and contributors (MIT). Uses DontStarveLuaJIT2 by fesily and contributors (Apache-2.0) and LuaJIT. Collision tree traversal references Bullet 3.25. Credits and licenses included. Cover and icon made with AI assistance.

[Third-party notices](../NOTICE.md)
