# DST FrameLab

《饥荒联机版》的两个独立性能模组，通过 [DontStarveLuaJIT2](https://github.com/fesily/DontStarveLuaJIT2) 的模组入口加载各自的 Lua 脚本和 Windows 原生 DLL。

**实测环境**　Windows x64 · DST 765779 · DontStarveLuaJIT2 3.6.1 普通版

**下载运行包**　[客户端 1.5.0](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-765779-c1.5.0-s1.4.0/FrameLab-ClientMod-765779-v1.5.0.zip)　·　[服务端 1.4.0](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-765779-c1.5.0-s1.4.0/FrameLab-WorldMod-765779-v1.4.0.zip)　·　[双端合包](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-765779-c1.5.0-s1.4.0/FrameLab-Win64-765779-World1.4.0-Client1.5.0.zip)

[发布说明](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-765779-c1.5.0-s1.4.0) · [校验清单](https://github.com/dax-sg/DST-FrameLab/releases/download/win64-765779-c1.5.0-s1.4.0/SHA256SUMS.txt) · [客户端设置](client/模组版说明.md) · [专服设置](server/模组版说明.md) · [从源码构建](BUILD.md) · [来源与许可](NOTICE.md)

## 选择模组

| 使用场景 | 版本与源码 | 放进 `mods` 的目录 | 主要功能 |
| --- | --- | --- | --- |
| 加入他人的房间 | [FrameLab Client 1.5.0](client/) | `FrameLabClient` | 本地空间查询、Lua 调用、动画合批、收包和进程内存统计 |
| 自己开房或运行 Windows 专服 | [FrameLab 1.4.0](server/) | `FrameLab` | 碰撞树遍历、空间查询、行为树状态保存和集中补帧限制 |

在同一台电脑上开房并游玩，直接下载双端合包即可。独立专服只需要服务端，其他玩家无需跟装。客户端无法改变远程服务器的模拟速度。

## 安装运行包

1. 确认已启用对应版本的 LuaJIT2。关闭游戏和本机专服，将旧版同名目录移到 `mods` 外备份。
2. 解压所需的运行包到对应游戏的 `mods` 目录。检查 `modinfo.lua`、`plugin.json` 和 DLL 在同一层。Git 源码需要先[编译](BUILD.md)。
3. 在客户端模组或世界模组中启用对应项。专服按分片配置，地面与洞穴分别处理。完整重启后在对应控制台执行 `c_framelab()`，间隔十几秒再次执行可查看采样变化。

无需运行安装脚本、替换 `bin64` 文件或写入 LuaJIT2 工坊目录。不要与 StarveJIT、其他 FrameLab 加载器或旧版同时启用。游戏或宿主更新后，先核对版本和兼容性。停用原生模组后需完全退出并重启进程。

## 性能与适用范围

- **服务端**默认 `BulletStepMode=0`，保留游戏请求的物理子步上限。限制连续补帧可以缓解积压，持续过载时世界仍可能变慢。既有测试中，夜间 1,000 只活跃蜘蛛合计约 30 TPS，1,504 实体混战没有稳定达到 30 TPS。详见[服务端实测与限制](server/兼容性核对.md)。
- **客户端**只对通过校验的原版资源尝试动画合批。出现显示异常可关闭该项并重启。低内存启动方式需要[单独设置](client/模组版说明.md)，仅安装模组会沿用宿主默认分配器。详见[客户端实测与限制](client/兼容性核对.md)。
- 联机验证使用本机客户端和离线地面专服。洞穴、远程多人联机和其他版本组合仍需单独验证。

### 实测摘要

Windows 10 x64、i7-12700F、DST 765779。服务端在同一离线地面存档对比两个版本，均使用默认物理设置。蜘蛛场景按总逻辑帧数和总时长计算，混战场景取逐轮 TPS 中位数。

| 服务端场景 | FrameLab 1.3.1 | FrameLab 1.4.0 |
| --- | ---: | ---: |
| 夜间 1,000 只活跃蜘蛛，指定 4 个逻辑处理器 | 30.00 TPS | 30.01 TPS |
| 1,504 实体混战，指定 4 个逻辑处理器，20 秒 | 26.54 TPS | 26.16 TPS |
| 1,504 实体混战，指定 4 个逻辑处理器，45 秒 | 24.83 TPS | 26.07 TPS |
| 1,504 实体混战，Windows 默认调度，45 秒 | 16.88 TPS | 17.97 TPS |

客户端两种启动方式均使用 1.5.0。下表为每种方式各 3 轮的进程私有提交峰值中位数。实际占用会随世界、模组和硬件而变化。

| 客户端场景 | 默认启动 | 可选低内存启动 | 峰值减少 |
| --- | ---: | ---: | ---: |
| 440 个动画实体 | 4,805.3 MiB | 4,043.7 MiB | 761.6 MiB |
| 640 个联网实体 | 4,856.3 MiB | 4,121.8 MiB | 734.5 MiB |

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

