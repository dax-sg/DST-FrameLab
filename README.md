# DST FrameLab

《饥荒联机版》的两个独立性能模组，通过 [DontStarveLuaJIT2](https://github.com/fesily/DontStarveLuaJIT2) 的模组入口加载各自的 Lua 脚本和 Windows 原生 DLL。

**实测环境**　Windows x64 · DST 765779 · DontStarveLuaJIT2 3.6.1 普通版

[构建与测试](BUILD.md) · [服务端说明](server/模组版说明.md) · [客户端说明](client/模组版说明.md) · [来源与许可](NOTICE.md)

## 选择模组

| 使用场景 | 版本与源码 | 放进 `mods` 的目录 | 主要功能 |
| --- | --- | --- | --- |
| 加入他人的房间 | [FrameLab Client 1.5.0](client/) | `FrameLabClient` | 本地空间查询、Lua 调用、动画合批、收包和进程内存统计 |
| 自己开房或运行 Windows 专服 | [FrameLab 1.4.0](server/) | `FrameLab` | 碰撞树遍历、空间查询、行为树状态保存和集中补帧限制 |

房主可以同时启用两端。专服只需要服务端，其他玩家无需跟装。客户端无法改变远程服务器的模拟速度。

## 安装运行包

1. 确认已启用对应版本的 LuaJIT2。关闭游戏和本机专服，将旧版同名目录移到 `mods` 外备份。
2. 解压所需的运行包到对应游戏的 `mods` 目录。检查 `modinfo.lua`、`plugin.json` 和 DLL 在同一层。Git 源码需要先[编译](BUILD.md)。
3. 在客户端模组或世界模组中启用对应项。专服按分片配置，地面与洞穴分别处理。完整重启后在对应控制台执行 `c_framelab()`，间隔十几秒再次执行可查看采样变化。

无需运行安装脚本、替换 `bin64` 文件或写入 LuaJIT2 工坊目录。不要与 StarveJIT、其他 FrameLab 加载器或旧版同时启用。游戏或宿主更新后，先核对版本和兼容性。停用原生模组后需完全退出并重启进程。

## 性能与适用范围

- **服务端**默认 `BulletStepMode=0`，保留游戏请求的物理子步上限。限制连续补帧可以缓解积压，持续过载时世界仍可能变慢。既有测试中，夜间 1,000 只活跃蜘蛛合计约 30 TPS，1,504 实体混战没有稳定达到 30 TPS。详见[服务端实测与限制](server/兼容性核对.md)。
- **客户端**只对通过校验的原版资源尝试动画合批。出现显示异常可关闭该项并重启。低内存启动方式需要[单独设置](client/模组版说明.md)，仅安装模组会沿用宿主默认分配器。详见[客户端实测与限制](client/兼容性核对.md)。
- 联机验证使用本机客户端和离线地面专服。洞穴、远程多人联机和其他版本组合仍需单独验证。

## 从源码开始

在仓库根目录运行以下命令。需要 Windows x64、Python 3.10 及以上和 Zig，复核本次发布建议使用 Python 3.13.9 与 Zig 0.14.1。

```powershell
python .\build.py --verify
```

构建后，`client/release/` 与 `server/release/` 各含运行包、对应的源码包和校验清单。`dist/` 存放双端运行合包。修改源码后可去掉 `--verify` 构建自己的版本。

| 入口 | 客户端 | 服务端 |
| --- | --- | --- |
| Lua 启动与配置 | [plugin_main.lua](client/localmod/FrameLabClient/plugin_main.lua) | [plugin_main.lua](server/localmod/FrameLab/plugin_main.lua) |
| 原生模块 | [framelab.c](client/src/framelab.c) | [framelab.c](server/src/framelab.c) |
| 优化说明 | [渲染、查询与内存](client/模组版优化对照.md) | [物理、查询与调度](server/模组版优化对照.md) |
| 测试输入 | [客户端场景](client/tests/live/README.md) | [服务端场景](server/tests/live/README.md) |

本项目为独立适配，包含经修改的 StarveJIT 优化、LuaJIT2 接口及相关第三方代码。署名、上游版本和许可文件见[来源与许可](NOTICE.md)。仓库不包含游戏文件、完整 Lua 虚拟机或玩家存档。

