# FrameLab 世界模拟优化 1.4.0

Windows x64 · DST 765779 · DontStarveLuaJIT2 3.6.1 普通版

这一版加快碰撞候选遍历、空间查询和行为树状态保存。默认 `BulletStepMode=0`，沿用游戏要求的物理子步上限。正常 30 Hz 逻辑帧继续执行两个 60 Hz 物理子步。负载超过机器承载能力时，仍可能低于 30 TPS。

## 安装

彻底关闭游戏和本机专服，把旧 `FrameLab` 文件夹移到 `mods` 外备份。将 `FrameLab-WorldMod-765779-v1.4.0.zip` 解压到运行世界的游戏目录 `mods`，检查 `mods/FrameLab/modinfo.lua` 与 `FrameLabWorld.dll` 在同一层，启用世界模组并完整重启。地面与洞穴分别配置。客户端不需要此包。不要将客户端的低内存启动参数加到专服。

[安装、停用和开关](模组版说明.md) · [实现和兼容边界](模组版优化对照.md) · [实测与限制](兼容性核对.md) · [构建](BUILD.txt) · [来源与许可](localmod/NOTICE.txt)

运行包 SHA-256 为 `b0d27e83124994eef6aea3895b0df587410eec12adb807d3368ecca56d7c7c2c`。服务端 DLL 为 `33c4205ef8cb9ca441a7a877e138876a54a74ca2f6d2eda4175304012a4a5fcc`。
