# FrameLab 客户端 1.5.0

Windows x64 · DST 765779 · DontStarveLuaJIT2 3.6.1 普通版

这版增加 Windows 进程内存统计和可选的低内存启动方式。保留 1.4.1 的动画、空间查询、网络和调用兼容修复。客户端的物理步数、时间、画质和分辨率设置均未改变。

## 安装

完全退出游戏，将旧的 `FrameLabClient` 目录移出 `mods` 备份。解压 `FrameLab-ClientMod-765779-v1.5.0.zip` 到游戏安装目录的 `mods`。确认 `mods/FrameLabClient/modinfo.lua` 和 `FrameLabClient.dll` 在同一目录。在客户端模组菜单中启用并完整重启游戏。源码包无需安装。

仅更新模组时仍使用 LuaJIT2 的默认分配器。希望减少内存占用时，请按[安装说明](模组版说明.md)单独设置客户端的 Steam 启动选项。在游戏本地控制台执行 `c_framelab()` 查看内存读数。停用前先还原启动选项。

[功能与适用范围](模组版优化对照.md) · [实测与限制](兼容性核对.md) · [构建](BUILD.txt) · [来源和许可](localmod/NOTICE.txt)

运行包 SHA-256 为 `ca5b773d06657ffa88fa1ce9d2c447b442179e14f9e4e584635c690e01bc2fc6`。客户端 DLL 为 `8c0adcb654ed3d20279bf2b9bae173e1d4793572182aa16802b7c3ce8276f5a8`。
