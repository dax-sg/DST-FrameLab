# Unit tests never launch the game. Supply trusted local Win64 test inputs.
param(
    [string]$Zig="zig.exe",
    [string]$GameRoot=$env:DST_GAME_ROOT,
    [string]$Output="",
    [string]$LuaRuntime="",
    [string]$LuaJIT=""
)
$ErrorActionPreference='Stop'
if (-not $GameRoot) {throw 'Pass -GameRoot or set DST_GAME_ROOT to the DST install directory.'}
if ((Split-Path -Leaf $GameRoot) -eq 'bin64') {$GameRoot=Split-Path -Parent $GameRoot}
$GameRoot=(Resolve-Path -LiteralPath $GameRoot).Path
$client=Join-Path $GameRoot 'bin64\dontstarve_steam_x64.exe'
$server=Join-Path $GameRoot 'bin64\dontstarve_dedicated_server_nullrenderer_x64.exe'
$bundle=Join-Path $GameRoot 'data\databundles\scripts.zip'
foreach ($file in @($client,$server,$bundle)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {throw "Missing test input $file"}
}
if (-not $Output) {$Output=Join-Path ([IO.Path]::GetTempPath()) ('FrameLab-unit-'+[guid]::NewGuid().ToString('N').Substring(0,8))}
$Output=[IO.Path]::GetFullPath($Output)
[IO.Directory]::CreateDirectory($Output)|Out-Null
$prev=$env:STARVEJIT_DST_WIN64_SCRIPTS_ZIP
Push-Location $PSScriptRoot
try {
    $env:STARVEJIT_DST_WIN64_SCRIPTS_ZIP=$bundle
    $exe=Join-Path $Output 'fl_unit.exe'
    & $Zig cc -std=c11 -municode -O2 -Werror -Wall -Wextra -fno-strict-aliasing -ffp-contract=off -o $exe tests/unit.c
    if ($LASTEXITCODE -ne 0) {throw 'Test compilation failed'}
    & $exe $server $client
    if ($LASTEXITCODE -ne 0) {throw 'Unit test failure'}
    $matrix=Join-Path $Output 'matchmatrix.exe'
    & $Zig cc -std=c11 -O2 -Werror -Wall -Wextra -fno-strict-aliasing -ffp-contract=off -o $matrix tests/matchmatrix.c
    if ($LASTEXITCODE -ne 0) {throw 'FindEntities matrix compilation failed'}
    & $matrix
    if ($LASTEXITCODE -ne 0) {throw 'FindEntities matrix failed'}
    if ($LuaJIT) {
        & $LuaJIT tests/mesh_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "Mesh controller tests failed"}
        & $LuaJIT -joff tests/mesh_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "Mesh interpreted tests failed"}
        & $LuaJIT tests/controller.lua
        if ($LASTEXITCODE -ne 0) {throw 'Lua controller tests failed'}
        & $LuaJIT -joff tests/controller.lua
        if ($LASTEXITCODE -ne 0) {throw 'Interpreted controller tests failed'}
    }
    if ($LuaRuntime) {
        $vm=(Resolve-Path -LiteralPath $LuaRuntime).Path
        foreach ($case in @('physics114','packet114')) {
            $verifyExe=Join-Path $Output ($case+'.exe')
            $caseSource=Join-Path $PSScriptRoot ('tests/'+$case+'.c')
            & $Zig cc -std=c11 -municode -O2 -fno-strict-aliasing -ffp-contract=off -o $verifyExe $caseSource
            if ($LASTEXITCODE -ne 0) {throw "Compilation failed for $case"}
            & $verifyExe $vm
            if ($LASTEXITCODE -ne 0) {throw "Checks failed for $case"}
        }
    }
} finally {
    Pop-Location
    $env:STARVEJIT_DST_WIN64_SCRIPTS_ZIP=$prev
}
