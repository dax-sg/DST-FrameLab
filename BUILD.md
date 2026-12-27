# 构建 FrameLab · Build FrameLab

[简体中文首页](README.md) · [English overview](README.en.md) · [发布核验 / Release checks](docs/release-1150-1120/README.md)

**Windows x64 · DST 768999 · Client 1.15.0 · Server 1.12.0 · V8 P17.2 / 81704**

## 从源码构建

保留整个仓库目录结构。客户端和服务端共用 `core/`、`loading/`、`profiles/` 和 `tools/`。若只想安装模组，请下载 [Release 的运行包](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768999-c1.15.0-s1.12.0)。构建不需要工坊版 DLL、游戏存档或运行中的 Steam。实际游玩时仍需单独安装 [DontStarveLuaJIT2 普通版](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=schinese)。

### 工具准备

在 Windows 64 位下准备 Python 3.10 或更高的 64 位版本、PowerShell 7、CMake、Ninja、MinGW-w64 的 GCC 和 G++、Zig。让 `pwsh.exe`、`cmake.exe`、`ninja.exe`、`gcc.exe`、`g++.exe`、`zig.exe` 和 `luajit.exe` 可从 PATH 找到。LuaJIT 用于额外的 Lua 离线用例。环境变量 `DSTFAST_TOOLS` 可指定 MinGW 的 bin 目录，`FL_ZIG` 或 `--zig` 可指定 Zig 可执行文件。

建议使用干净的纯英文短路径。打开 PowerShell，在仓库根目录执行以下命令。

```powershell
python -B build.py --run-tests --verify
python -B tools/check_local.py out/stage/mods
```

首条命令调用 `build.ps1`，配置 CMake 的 Release 构建，使用 Ninja 编译并运行 CTest，再把两个模组安装到独立的输出目录。`--verify` 将每个安装文件和 ZIP 与发布清单逐项比对。本次找到 LuaJIT 时为 31 项测试。未检测到 LuaJIT 时仅注册 23 项，建议先补齐工具，再换一个干净构建目录重新配置。

| 输出 | 用途 |
| --- | --- |
| `out/stage/mods/FrameLabClient/` | 客户端，含 `FrameLabClient.dll` |
| `out/stage/mods/FrameLab/` | 服务端，含 `FrameLabWorld.dll` |
| `dist/` | 分端和合并运行包、SHA-256 清单 |

- 仅打包一端可加 `--target client` 或 `--target server`。CMake 仍构建共享工程。可用 `--jobs 5`、`--build-dir out`、`--dist dist` 指定并行度和输出目录。只需编译与测试可直接运行 `.\build.ps1 -RunTests`。
- 新增或修改代码时可去掉 `--verify` 生成自己的包。工具链、压缩库版本或代码差异都可能改变哈希。请保留正式发布的校验清单，单独检查差异。
- 中文路径遇到编译器限制时，在仓库外新建独立镜像。以下命令只构建测试并检查安装目录。

```powershell
python -B tools/ascii_build.py --work C:\FrameLabBuild --tests
python -B tools/check_local.py C:\FrameLabBuild\build\stage\mods
```

### 维护和校验

运行 `cmake -P tools/compose.cmake` 检查分片源码与组合文件是否一致。只有主动编辑了对应的分片源码后，才需运行 `cmake -DFL_WRITE=ON -P tools/compose.cmake` 重新生成组合文件并审查差异。详见 [V8 架构](架构与维护.md)。

公开比对使用 [files.json](docs/release-1150-1120/files.json)、[mod-files.json](docs/release-1150-1120/mod-files.json) 和 [SHA256SUMS.txt](docs/release-1150-1120/SHA256SUMS.txt)。`tools/verify_p172.py` 需要开发阶段的原始交付目录和本机实测证据。公开源码的构建、打包和验证均不依赖这些历史材料。

## Build from source

Keep the full repository. Both roles depend on `core/`, `loading/`, `profiles/` and `tools/`. To play without compiling, use the [runtime ZIP files](https://github.com/dax-sg/DST-FrameLab/releases/tag/win64-768999-c1.15.0-s1.12.0). The build uses no Workshop DLLs, live Steam session or game saves. To run the mods, install [standard DontStarveLuaJIT2](https://steamcommunity.com/sharedfiles/filedetails/?id=3444078585&l=english) separately.

### Prerequisites and commands

Use Windows x64, 64-bit Python 3.10+, PowerShell 7, CMake, Ninja, MinGW-w64 GCC and G++, Zig and LuaJIT on PATH. Optionally point `DSTFAST_TOOLS` at the MinGW bin directory and `FL_ZIG` or `--zig` at the Zig executable. Put `luajit.exe` on PATH before configuring to include the eight Lua tests. A full CTest run has 31 tests. With no LuaJIT, CMake registers 23. Use a fresh build directory after changing tool discovery.

From the repository root in PowerShell, preferably under a short ASCII path, run the following.

```powershell
python -B build.py --run-tests --verify
python -B tools/check_local.py out/stage/mods
```

`build.py` calls `build.ps1` to configure a Release build with CMake and Ninja, compile, run CTest and stage both roles. Inspect `out/stage/mods/FrameLabClient/FrameLabClient.dll` and `out/stage/mods/FrameLab/FrameLabWorld.dll`. The `dist/` directory holds separate and combined runtime ZIPs and checksums.

- Select packages with `--target client` or `--target server`. CMake still builds both roles. Override defaults with `--jobs 5`, `--build-dir out` and `--dist dist`. Use `.\build.ps1 -RunTests` to skip packaging.
- `--verify` checks staged files and archives against the [published manifests](docs/release-1150-1120/README.md). Compiler, ZIP compression or source differences may change hashes. For a modified build, omit this option and compare outputs separately. Keep the published checksums intact.
- If a compiler has trouble with a non-ASCII path, use `python -B tools/ascii_build.py --work C:\FrameLabBuild --tests` with a separate directory outside the checkout. Inspect its `build\stage\mods` directory with `tools/check_local.py`.
- Run `cmake -P tools/compose.cmake` to check composed files. After editing their source fragments, regenerate with `cmake -DFL_WRITE=ON -P tools/compose.cmake` and review the diff. The historical `tools/verify_p172.py` checks a private development archive. Public builds use `build.py --verify`.

## 本次构建环境 · Reference toolchain

Python 3.13.9 x64 · PowerShell 7.7 · CMake 4.5.1 · Ninja 1.13.2 · MinGW-w64 x86_64 GCC/G++ 16.2.0 (UCRT, POSIX, SEH) · Zig 0.14.1 · LuaJIT 2.1

测试通过说明离线用例通过。游戏内实测条件和限制另见[发布核验](docs/release-1150-1120/README.md)。The [verification report](docs/release-1150-1120/README.md) distinguishes the offline suite from in-game checks.
