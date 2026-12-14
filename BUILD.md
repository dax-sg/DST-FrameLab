# Windows x64 构建与复核

[返回首页](README.md) · [客户端独立构建](client/BUILD.txt) · [服务端独立构建](server/BUILD.txt)

## 工具

使用 Windows x64、Python 3.10 或更高版本、Zig 0.14.1。发布版本使用 Python 3.13.9，测试脚本使用 PowerShell 7。将 `python.exe` 和 `zig.exe` 加入 PATH，或者通过 `--zig` 指定 Zig 完整路径。打包脚本仅依赖 Python 标准库。

编译无需安装 Steam 或启动游戏。只有资源校验、使用实际运行库的单元测试和实机复测需要额外文件。

## 构建

在仓库根目录打开 PowerShell，按需要选择命令。

```powershell
# 同时生成两端以及运行合包，校验本次发布的 DLL 和运行包
python .\build.py --verify

# 只编译一端
python .\build.py --target client
python .\build.py --target server

# 使用明确指定的编译器路径
python .\build.py --zig "C:\Tools\zig\zig.exe"
```

| 目录 | 构建结果 |
| --- | --- |
| `client/release/` | 客户端 1.5.1 运行包、单端源码包、`SHA256SUMS.txt` |
| `server/release/` | 服务端 1.4.1 运行包、单端源码包、`SHA256SUMS.txt` |
| `dist/` | 两端一起构建时生成的运行合包和 `SHA256SUMS.txt` |

编译会在对应工程的 `build/` 和 `localmod/` 下写入 DLL。请用 `release/` 或 `dist/` 中的运行包安装，保留随包的声明与许可。只构建一端不会刷新已有合包。构建失败时，先检查错误信息，避免误用上次的输出。

`--verify` 校验运行文件与本次基准的 SHA-256。编译器、压缩库、源文件或构建选项的变化都可能使摘要不同。自行修改代码时用 `python .\build.py` 重新打包，并按实际结果另行测试。单端源码包只包含对应工程，不包含仓库根目录文件。

## 发布基准

| 文件 | SHA-256 |
| --- | --- |
| `FrameLabClient.dll` | `7bda0f695148bc48174ca35f031886fe4f6c6bb25335d744ef0f4431a77c1714` |
| `FrameLabWorld.dll` | `6810b008c389be44fd2a165eb6dc8de4cdb9d3457f0a51ca036dae6f7e2c61ff` |
| `FrameLab-ClientMod-765779-v1.5.1.zip` | `e941bfe13be6530339dd87bb49891b889978b8d134ec8ccd0ebc9414e868d881` |
| `FrameLab-WorldMod-765779-v1.4.1.zip` | `eb8e6dac980d4e28967f7b6a53be2de1d07fa904cc367536c08a4f809144face` |
| `FrameLab-Win64-765779-World1.4.1-Client1.5.1.zip` | `7045aa4bc2f6a4342b51b1ac3bb8be625decb94ec40211cc7bed4d3d6ce928fc` |

## 可选复核

从仓库根目录运行以下命令可检查测试输入，不会启动游戏。混战输入另需两份匹配的上游脚本，详见[服务端场景](server/tests/live/README.md)。

```powershell
python -B .\client\tests\live\inputs150.py
python -B .\server\tests\live\inputs140.py
```

两端的 `test.ps1` 均包含 1,572,480 组标签匹配对照，覆盖重复必需标签、禁止标签、任选标签和两种索引设置。服务端也检查等距和近距离时的排序回退。游戏内验证方法见[客户端](client/tests/live/README.md)与[服务端](server/tests/live/README.md)。

本地单元测试需要构建 765779 的客户端、专服和 `scripts.zip`。将下面的 `$steam` 指向实际 Steam 库的 `steamapps` 目录。工坊库不在同盘时，请单独调整 `$vm`。`-LuaRuntime` 使用普通版 3.6.1 的 `lua51DS.dll`。独立的 `luajit.exe` 用于客户端控制器测试。

```powershell
$steam = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Steam\steamapps'
$game = Join-Path $steam "common\Don't Starve Together"
$vm = Join-Path $steam 'workshop\content\322330\3444078585\deps\lua51DS.dll'
python .\client\tools\check_assets.py "$game"
.\server\test.ps1 -GameRoot $game -LuaRuntime $vm
.\client\test.ps1 -GameRoot $game -LuaRuntime $vm -LuaJIT (Get-Command luajit.exe).Source
```

这些检查不会启动游戏。省略 `-LuaRuntime` 会跳过实际运行库检查，省略 `-LuaJIT` 会跳过客户端 Lua 控制器检查。历史图形计时工具 `client/tests/live/capture.c` 只接受 `C:\FrameLabTests\one\` 下的隔离测试副本，不参与构建。`tests/live/` 中部分场景会改变世界或退出游戏，仅用于独立临时存档。

## 目录与版本管理

两端各自保留可单独构建的完整源码。即使部分文件同名，也可能包含不同的条件编译、兼容检查和发布配置。`.gitattributes` 保留各文件原有的换行字节，避免 Windows 上自动换行转换改变运行包和测试输入。`.gitignore` 排除生成物、本机配置和测试临时文件。

[客户端验证数据](client/results/verification.json)与[服务端验证数据](server/results/verification.json)记录本版的实测结果。更新时请同时核对版本号、宿主、发布摘要和实测范围。发布前应检查 `git status`，确认没有将游戏文件或个人配置加入源码仓库。
