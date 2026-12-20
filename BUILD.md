# 编译 FrameLab · Build FrameLab

客户端 1.12.0 / 服务端 1.10.0 · Windows x64 · DST 768736 · 大雄(山哥)

[首页](README.md) · [English instructions](#english) · [文件校验](docs/release-1120-1100/README.md) · [第三方许可](NOTICE.md)

## 准备工具

请下载完整仓库。`client`、`server` 共用 `loading`、`profiles` 和根目录的 CMake 工程。构建过程直接从源码生成两个 DLL，无需下载原版加载 DLL、游戏文件或私人存档。运行模组仍需安装 DontStarveLuaJIT2 普通版。

| 工具 | 复核版本 | 用途 |
| --- | --- | --- |
| PowerShell 7 | 7.7.0 | 运行 `build.ps1` |
| Zig | 0.14.1 | 编译原生 C 模块 |
| MinGW-w64 x64 GCC / G++ | 16.2.0 | 编译 C++ 加载器、依赖并链接 DLL |
| CMake / Ninja | 4.4.4 / 1.13.2 | 配置、构建和安装 |
| 64 位 Python / zlib | 3.13.9 / 1.3.1 | 可选，打包及部分离线测试。打包脚本使用标准库，要求 Python 3.10 及以上 |
| `luajit.exe` | LuaJIT 2.1 | 可选，配置 CMake 时可见才会加入四项 Lua 测试 |

在 PowerShell 7 中打开仓库根目录。将 `zig.exe`、`gcc.exe`、`g++.exe`、`cmake.exe`、`ninja.exe` 加入 PATH。也可设置 `FL_ZIG` 为 Zig 可执行文件路径，`DSTFAST_TOOLS` 为工具目录。脚本仅在构建期间调整 PATH。

## 构建和打包

只需编译时使用第一条命令。若要测试并生成 ZIP，直接运行第二组命令。

```powershell
.\build.ps1 -RunTests
```

```powershell
python -B .\build.py --run-tests --verify
Get-Content .\dist\SHA256SUMS.txt
```

- `build.ps1` 使用 `-Zig`、`-BuildDir`、`-Jobs` 参数。`build.py` 对应 `--zig`、`--build-dir`、`--jobs`，另有 `--dist`。默认目录分别为 `out` 和 `dist`。首次构建或切换编译器请使用新的空构建目录。
- `--target client` 或 `--target server` 只打包所选一端，仍编译共用工程的两个目标。默认两端分别打包并生成双端合包。原有 `tools/local_mod_pack.py` 入口转到根目录脚本。
- `--verify` 对照 [43 个文件的 SHA-256](docs/release-1120-1100/files.json) 和 [ZIP 校验值](docs/release-1120-1100/SHA256SUMS.txt)。修改源码或使用其他工具版本时，去掉这个选项以生成自己的包。脚本仍会检查目录、文件名、版本及压缩包解压后的内容。工具链或 zlib 差异可能改变摘要。
- 完整的客户端目录为 `out/stage/mods/FrameLabClient`，包含 `FrameLabClient.dll`。服务端为 `out/stage/mods/FrameLab`，包含 `FrameLabWorld.dll`。`framelab_world.lua`、`framelab_health.lua` 和各自的许可由安装步骤放入目录。客户端还包含 `framelab_panel.lua`。单独复制 `localmod` 会缺少文件。
- 构建脚本不会替你安装到游戏目录，也不会上传工坊。测试加载器使用 CTest，配置时能找到 LuaJIT 应有 19 项，找不到时有 15 项。

## 可选的游戏版本离线核对

可先运行 `python -B .\tools\check_game.py`。指定其他 Steam 库时加 `--steamapps` 和相应的 steamapps 目录。预检通过只说明文件特征符合预期，实际加载结果请在游戏内检查。

以下测试只读取本机游戏和前置的对应版本文件，不启动游戏。将 `$apps` 指向实际的 Steam 库。请使用受信任的 DST 768736 与 DontStarveLuaJIT2 普通版 3.7.0。`verify_saves.py` 会核对输入版本的哈希。更多说明见[实测记录](验证记录.md)。

```powershell
$apps = Join-Path ${env:ProgramFiles(x86)} 'Steam\steamapps'
$game = Join-Path $apps "common\Don't Starve Together"
$vm = Join-Path $apps 'workshop\content\322330\3444078585\deps\lua51DS.dll'
$jit = (Get-Command luajit.exe).Source
$zig = (Get-Command zig.exe).Source
$py = (Get-Command python.exe).Source

.\client\test.ps1 -Zig $zig -GameRoot $game -LuaRuntime $vm -LuaJIT $jit -Output .\out\client-tests
.\server\test.ps1 -Zig $zig -GameRoot $game -LuaRuntime $vm -LuaJIT $jit -Python $py -Output .\out\server-tests
& $py -B .\loading\tests\verify_saves.py --scripts "$game\data\databundles\scripts.zip" --vm $vm
```

## English

Each native module contains profiles for 765779, 768513 and 768736. Only 768736 was exercised in the current game tests. Run `python -B tools/check_game.py` for a local preflight. Each package includes the shared world reader and health script. The client also needs `framelab_panel.lua`. The installed folders contain 22 client files and 21 server files.

Use a complete checkout on Windows x64. Keep both `loading` and `profiles` for each role. Put PowerShell 7, Zig, x64 MinGW-w64 GCC/G++, CMake and Ninja on PATH. The table above lists the verified versions. The main build needs no game files and fetches no standalone loading DLLs.

- Run `.\build.ps1 -RunTests` at the repository root. With `luajit.exe` on PATH at configure time, CTest runs 19 tests. Without it the four Lua cases are omitted. Use `-Zig` for an explicit compiler path and `-BuildDir` to select a fresh output directory.
- To build, test, package and compare with this release, run `python -B .\build.py --run-tests --verify` with 64-bit Python 3.10 or newer. A different compiler or zlib version can change hashes. Omit `--verify` for a custom build. Select `--target client` or `--target server` to package only one role. CMake builds both targets.
- Use complete folders under `out/stage/mods` or the ZIPs in `dist`. Keep all licenses. Nothing is installed into the game automatically. The optional version-specific tests above read local game inputs without starting the game. The release was tested with DST 768736 and standard DontStarveLuaJIT2 3.7.0.
