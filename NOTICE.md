# 来源与许可

FrameLab 作者　**大雄(山哥)**

FrameLab 是面向 DontStarveLuaJIT2 的独立适配项目，与 Klei、LuaJIT、DontStarveLuaJIT2 和 StarveJIT 没有官方隶属关系。第三方代码保留各自的版权声明和许可。本仓库没有为 FrameLab 自有部分另行指定统一开源许可证。

两个工程分别保留完整的 [客户端声明](client/localmod/NOTICE.txt)、[服务端声明](server/localmod/NOTICE.txt) 和对应的 [客户端许可目录](client/licenses/) 与 [服务端许可目录](server/licenses/)。以下索引用于查找具体来源。

| 组件 | 使用范围 | 原文 |
| --- | --- | --- |
| [StarveJIT](https://github.com/f1sherb0y/StarveJIT/tree/6f3672ba80689bf317a1b156c2c976e070f6906d) | f1sherb0y 与贡献者的部分引擎优化、表和测试，经过 Windows 适配，包含 [1.2.4 的移动和实体移除修复](https://github.com/f1sherb0y/StarveJIT/blob/v1.2.4/dst/sj_dst_opt_win64_server.c)、[1.2.6 和 1.2.7 的兼容性与收包修复](https://github.com/f1sherb0y/StarveJIT/tree/v1.2.7)、[1.2.8 的 Win64 数据](https://github.com/Noctice/StarveJIT/commit/3d8fc3a165eed9dc61eb91dd86d75b97e5c2ce38) 与 [1.1.7 相关修复](https://github.com/f1sherb0y/StarveJIT/blob/v1.1.7/dst/sj_dst_opt_win64_server.c) | [MIT](client/licenses/StarveJIT.txt) |
| [DontStarveLuaJIT2](https://github.com/fesily/DontStarveLuaJIT2/tree/a9295418bd2f90c1c8cd76ce85bf26268268bde4) | fesily 与贡献者提供的插件接口 `PluginSdk.h` | [Apache-2.0](client/licenses/DontStarveLuaJIT2.txt) |
| [LuaJIT](https://luajit.org/) | Mike Pall 与贡献者的 LuaJIT 2.1 及相关 Lua 声明，使用适配版头文件 | [版权与许可](client/licenses/LuaJIT.txt) |
| [Bullet 3.25](https://github.com/bulletphysics/bullet3/blob/3.25/src/BulletCollision/BroadphaseCollision/btDbvt.h) | 服务端的碰撞树遍历参考 Erwin Coumans 的实现，已改写并保留顺序与回退路径 | [zlib](server/licenses/Bullet.txt) |
| Zig 与相关工具链组件 | 两端原生模块构建工具及附带的许可文本 | [Zig](client/licenses/Zig.txt) · [libc++](client/licenses/libcxx.txt) · [libc++abi](client/licenses/libcxxabi.txt) · [libunwind](client/licenses/libunwind.txt) |
| miniz | 双端 ZIP 读取及解压 | [许可原文](loading/third_party/miniz/LICENSE) |
| libdeflate | 双端内存解压 | [许可原文](loading/third_party/libdeflate/COPYING) |
| MinHook | 客户端原生入口 | [许可原文](loading/third_party/minhook/LICENSE.txt) |

运行包打包脚本会将所在工程的 `localmod/NOTICE.txt` 和相应的第三方许可文本一并写入模组目录。独立分发源码或运行包时，请同时保留对应的说明与许可文件。

