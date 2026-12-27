# FrameLab Server 1.12.0 | Surface, caves and busy worlds

[简体中文](README.md) · [Project](../README.en.md) · [Changelog](../CHANGELOG.en.md) · [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184&l=english) · [Runtime ZIP](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-768999-c1.15.0-s1.12.0/FrameLab-WorldMod-768999-v1.12.0.zip)

Author 大雄(山哥) | Windows x64 | Tested with DST 768999 and standard DontStarveLuaJIT2 3.7.1

For hosts and dedicated servers. Reduce repeated work during startup, save restoration, collision checks, nearby entity searches, creature AI and network replication. Guests can join without this mod. For rendering, faster joins and cave travel on your own PC, see [FrameLab Client](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180&l=english).

## Install or update

- Install and enable the standard edition of [DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=english) on the machine running the server. Check that server LuaJIT is enabled. A dedicated installation has its own program directory. The prerequisite loads the unsigned `FrameLabWorld.dll` from the mod folder. Use a source you trust.
- Hosts can enable FrameLab in the world's server mods. On a two-shard server, enable both the prerequisite and FrameLab on Master and Caves. Surface-only servers can use this mod without shard coordination.
- Updating from 1.11.2 keeps the subscription, save format and all four settings. Save and back up the world first. Let Steam finish downloading, then fully restart both shards. For manual installs, update the complete folder including all scripts.
- Run `c_framelab_health()` separately on Master and Caves. Look for server 1.12.0 and DLL build 11200. Run `c_framelab_modules()` for V8 revision 81704. If a shard shows an old build, check its download folder, duplicate copies and launch path.

## Changes in 1.12.0

- **Harvest Mysterious Realm** Fixed missing Lua modules such as `hmrmain/hmr_stacksize_upgrade` during prefab registration. If a file is absent from the directory, the original loader still gets a chance to supply the module. Real errors remain visible.
- **Restore Fast loading** If you used `FastJoin=0` as a workaround, updates preserve that choice. To resume acceleration, turn Fast loading on for both shards and restart them. Keep the existing save. No replacement scripts are needed.
- **Test scope** With [Harvest Mysterious Realm 1.1.4.6](https://steamcommunity.com/sharedfiles/filedetails/?id=3609964985&l=english), the in-game host created and reloaded a two-shard world. All ten modules loaded on both shards. A player travelled to the caves and back. We also checked configuration handling in the standalone server scripts.
- **Troubleshooting** Keep workshop-ID folder names. Empty shards may pause until a player joins. Report the first error on the affected shard.

## The four settings

- **Fast loading | On** Each shard preloads and decompresses scripts in RAM, prioritizing files requested now. Reuse verified Workshop paths, translations and mod sources. Learn the read order for this mod set during the session. Recheck changed files. Encrypted scripts, unknown formats and custom loaders retain their original handling.
- **Large save support | Automatic** If supported world, cave or entity group data hits the LuaJIT constant limit during compilation, retry in RAM without rewriting the save. You can select Off or Auto + details. Check `c_framelab_save()`. World initialization still has to finish. This cannot repair arbitrary corruption.
- **CPU split | Off** Playing and hosting on the same PC? Set both mods to Auto, restart and join the same world. With enough physical cores, the two processes can use separate cores. Existing affinity restrictions or a missing match can prevent activation. Check both for `cpu_split=active`.
- **Loading profiler | Off** For diagnostics, set a separate `LOADPROF_OUT` folder for each shard and restart. Acceleration caches reside in RAM and are released on exit. Normal saves and logs still go to disk. No large disk cache is created.

## Startup, saves and caves

**Lua startup** prepares scripts, translations and prefab data early. The game can read a requested file while prefetch is pending. Name indexes are built on demand. Custom searchers keep their original path. Script buffers can be released or reused as loading progresses.

**Entity restoration** reduces repeated event table creation and indexing. Only recognized stock functions are eligible. Skins, custom paths, special metatables and other mods' hooks keep their usual handling. The game owns spawn order, references and post-processing.

**Shard coordination** runs with Fast loading on matched local dedicated shards in one Windows session. Use the same executable, cluster and storage options with explicit Master and Caves roles. The wait budget is about 2.3 seconds for an already restored shard. The game handles connections, retries and player readiness. New maps may take longer when the generator retries missing required objects. Timing depends on the seed and world settings.

## Physics and simulation time

- A dynamic bounding box tree filters distant objects while preserving candidate order and touching boundaries. Removal cleans up related pairs. Deep trees and special callbacks retain stock handling.
- Reduced duplicate damping, motion prediction, inertia and grouping work. Shape updates check sphere, capsule and cylinder dimensions and ownership. Physics buffers are pooled by size.
- The default `BulletStepMode=0` preserves stock time steps, substeps, contacts, constraint solving and collision callbacks. Check `framelab.ini` if your server previously used manual overrides.
- At normal speed, brief backlogs are spread over later updates. Under sustained load the server may catch up by one extra step per update within game limits. Pause and speed changes follow game rules. Overloaded machines can still fall below 30 TPS.

## Large bases, combat and replication

- **Spatial queries** A second cache slot can serve nearby queries. FindEntities filters cells and tags before checking live distances, GUIDs and component ownership. Changed order or invalid data triggers a fresh lookup. Each caller receives its own result table.
- **Creature AI** Selected checks such as rabbit foraging and spider threat detection can rule out ineligible targets early. Mod callbacks go back to Lua. Behavior tree order, AI frequency and targeting rules are preserved.
- **Network and entities** Reduce repeated bitstream and unchanged-state work. Keep the existing protocol, RPCs and sync rate. Following, teleportation and wake-up callbacks remain under game control.

## Windows server setup

Add missing lines to `mods/dedicated_server_mods_setup.lua`.

```lua
ServerModSetup("3444078585")
ServerModSetup("3856217184")
```

Merge these entries into the return table of each shard's `modoverrides.lua`. Keep existing `configuration_options` and other mods.

```lua
["workshop-3444078585"] = { enabled = true },
["workshop-3856217184"] = { enabled = true },
```

Run `c_framelab_shard()` for local diagnostics in English or Chinese. Sample `c_framelab()` about 10 seconds apart to compare TPS, `Bullet_ms/tick`, skipped and deferred_ms. The client panel is local. Avoid stacking StarveJIT or standalone fast loaders. Include the shard and game and prerequisite versions in reports. Remove account details and keys.

## Manual installation

Extract the `FrameLab` folder from the runtime ZIP into the game's `mods/` directory. Check that `mods/FrameLab/modinfo.lua` sits next to `FrameLabWorld.dll`. Install the prerequisite separately. Enable only one copy of FrameLab for this role. The [source archive requires a build](../BUILD.md).

The Workshop examples above use subscription IDs. For a local install, use the actual folder name `FrameLab` on both shards and keep the rest of your mod list.

## Configuration reference

These values come from [modinfo.lua for 1.12.0](localmod/FrameLab/modinfo.lua). Defaults apply to new installs and missing options. Updates preserve saved choices.

| In-game label | Key | Default | Choices |
| --- | --- | --- | --- |
| CPU split | `CpuSplit` | `0` Off | `0` Off · `1` Auto (same PC) |
| Fast loading | `FastJoin` | `1` On | `0` Off · `1` On |
| Large save support | `LargeSaveMode` | `1` Automatic | `0` Off · `1` Automatic · `2` Auto + details |
| Loading profiler | `FastProfile` | `0` Off | `0` Off · `1` On |

## Credits

Includes adaptations from StarveJIT by f1sherb0y and contributors (MIT). Uses DontStarveLuaJIT2 by fesily and contributors (Apache-2.0) and LuaJIT. Collision tree traversal references Bullet 3.25. Licenses and credits included. AI-assisted cover and icon.

[Build](../BUILD.md) · [Release checks](../docs/release-1150-1120/README.md) · [Notices and corrections](../NOTICE.md)
