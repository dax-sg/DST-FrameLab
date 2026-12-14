# FrameLab 服务端 1.4.1

Windows x64 · DST 765779 · [DontStarveLuaJIT2 3.6.1 普通版](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585)

[在 Steam 订阅服务端](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217184) · [下载服务端运行包](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-765779-c1.5.1-s1.4.1/FrameLab-WorldMod-765779-v1.4.1.zip) · [查看上版工坊实测和 CSV](https://github.com/dax-sg/DST-FrameLab/tree/main/docs/workshop-20261215)

由房主或 Windows 专服启用，其他玩家无需安装。独立专服只需本版和前置。自己开房想同时改善画面，可搭配 [FrameLab 客户端](https://steamcommunity.com/sharedfiles/filedetails/?id=3856217180)。

## 1.4.1 修复了什么

`FindEntities` 的必需标签列表中，同一标签可以出现多次。例如只带一个 `A` 标签的实体也能匹配 `{"A", "A"}`。旧版按条目总数过早排除了这个实体。

候选的距离相等或极为接近时，改由游戏决定顺序。之前某些密集场景中，`FindEntity` 会在几个最近的目标里选中另一个。此次保持默认物理步长、子步上限和补帧策略。

[本版检查结果](results/verification.json) · [复现步骤](tests/live/README.md)

## 世界模拟优化

- **碰撞检测**　优化 Bullet 动态包围盒树的整理和遍历，按原顺序提交碰撞候选。通过邻接索引清理关联碰撞对，条件允许时原地更新碰撞组和掩码。
- **物理更新**　精简阻尼、运动与接触预测、积分、惯量计算、连通分量排序、形状和活跃状态更新。跳过已确认静止物体的重复同步，复用 4 类常用尺寸的内存池。
- **空间查询**　`FindEntities` 和注册查询先用空间格的标签摘要排除无匹配区域。在有必要标签的常规查询中，对含 24 至 2,048 个成员的格子每 64 个实体分组筛选。用 SSE2 加速短标签比较，复核实时位置、完整条件和次序。
- **AI 与实体**　原版行为树按深度优先顺序只写变化的状态。自定义 `SaveStatus`、复杂树或超过 192 个节点时走原方法。跳过空闲组件池，优化小集合与 GUID 查找，保留 AI 更新频率、寻路和攻击逻辑。
- **Lua 与网络**　优化 33 类调用、250 个方法的直调映射和 9 个代理入口，复用原版脚本包索引、解压器和字符串哈希，调大编译缓存上限。跳过未变化的同步数据，复用位流，精简预序列化清理，保留发包频率。

[逐项实现和兼容边界](模组版优化对照.md)包含 StarveJIT 1.1.6、1.1.7 相关接口修复、开关依赖和回退条件。

## 补帧与物理子步

正常一倍速下，30 TPS 对应约 33.3 ms 一帧。默认 `FramePacing=1` 使主模拟每次更新最多推进一个逻辑帧，有余量再逐步消化积压。最多保留 8 帧，约 267 ms，超过上限放弃追赶并计入 `lost_ms`。持续过载时世界时间仍可能变慢。

默认 `BulletStepMode=0`，保留游戏请求的物理子步上限。正常 30 Hz 逻辑帧通常对应两个 60 Hz 物理子步。实验模式 1、2 可能影响移动和碰撞，日常建议保留 0。

## 1.4.0 工坊版性能实测

Windows 10 x64、i7-12700F、默认调度，本机离线地面专服，夜间 1,000 只蜘蛛保留 AI、移动和物理。每轮测 1,200 个逻辑帧。

| 指标 | 对照 | 加服务端 1.4.0 |
| --- | ---: | ---: |
| 游戏 TPS，各 3 轮 | 纯 LuaJIT2 约 30 | 约 30 |
| 进程 CPU 用时中位数，各 3 轮 | 纯 LuaJIT2 29.58 秒 | 28.52 秒 |
| 物理耗时中位数 | 仅计时配置 13.32 ms/帧，2 轮 | 12.14 ms/帧，3 轮 |

默认组共请求和执行 7,200 个物理子步，跳过 0 个。CPU 用时中位数减少 3.6%，其中一轮多用 0.36 秒。纯 LuaJIT2 没有内部物理计时点，物理耗时的 8.9% 差异仅适用于同一 DLL 的两种带计时配置。

另测 3 次约 95 ms 的长帧，集中补帧 0 次。既有 1,504 实体混战测试中，每轮 45 秒，指定 4 个逻辑处理器时中位数 26.07 TPS，Windows 默认调度时 17.97 TPS。[既有测试条件与限制](兼容性核对.md)

## 启用与自查

**房主**　在服务器本机安装并启用 LuaJIT2，关闭「服务器禁用luajit」。备份存档，在世界的「服务器模组」中启用本版，完整重启。请勿启用旧加载器或独立 StarveJIT，也不要把客户端的低内存启动选项用于专服。

**工坊版专服**　保留已有配置，只补缺少的条目。用 `mods/dedicated_server_mods_setup.lua` 管理下载时加入以下两行。

```lua
ServerModSetup("3444078585")
ServerModSetup("3856217184")
```

在需要启用的每个分片的 `modoverrides.lua` 返回表内合并两项，再重启相应分片。

```lua
["workshop-3444078585"] = { enabled = true },
["workshop-3856217184"] = { enabled = true },
```

**手动 ZIP 版**　彻底关闭游戏和专服，将旧 `FrameLab` 目录移出 `mods`。把运行包解压到 `mods`，确认 `mods/FrameLab/modinfo.lua`、`plugin.json` 和 `FrameLabWorld.dll` 在同一层。按[本地版安装说明](模组版说明.md)用目录名启用，勿重复加载同端工坊版。

**确认加载**　进入世界后，在服务端控制台执行 `c_framelab()`。普通版应见 `v=1.4.1 mod=1`、`VM=1 jit=true` 和 `mode=0`。若仍见 `jit=false`，先检查前置是否在该分片启用。约 10 秒后再执行，查看 TPS、物理耗时、跳步、补帧积压、碰撞树和行为树计数。

[配置与诊断](模组版说明.md) · [构建](BUILD.txt) · [来源与许可](localmod/NOTICE.txt)

运行包 SHA-256 为 `eb8e6dac980d4e28967f7b6a53be2de1d07fa904cc367536c08a4f809144face`。服务端 DLL 为 `6810b008c389be44fd2a165eb6dc8de4cdb9d3457f0a51ca036dae6f7e2c61ff`。
