# Unit tests never launch the game. Files must match the supported build.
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
if ((Get-FileHash -LiteralPath $client).Hash -ne 'ade24a494876e67330cd6bdbacf6f6f9cfbbe45d4b07833182d2e384806d4100' -or
    (Get-FileHash -LiteralPath $server).Hash -ne '79ac1d23535e2e3ce37ca347b47742c97cca20be889815dc2795d6e4c43dd5f3' -or
    (Get-FileHash -LiteralPath $bundle).Hash -ne 'c29a5b6965c713665eaee2fd24cc18a1c499ae5569a3d93fe4b71dec062f07ba') {
    throw 'Expected both executables and scripts.zip from DST build 765779.'
}
if (-not $Output) {$Output=Join-Path ([IO.Path]::GetTempPath()) ('FrameLab-unit-'+[guid]::NewGuid().ToString('N').Substring(0,8))}
$Output=[IO.Path]::GetFullPath($Output)
[IO.Directory]::CreateDirectory($Output)|Out-Null
$prev=$env:STARVEJIT_DST_WIN64_SCRIPTS_ZIP
Push-Location $PSScriptRoot
try {
    $env:STARVEJIT_DST_WIN64_SCRIPTS_ZIP=$bundle
    $exe=Join-Path $Output 'fl_unit.exe'
    & $Zig cc -std=c11 -municode -O2 -Werror -Wall -Wextra -fno-strict-aliasing -ffp-contract=off -o $exe tests/unit.c -lbcrypt
    if ($LASTEXITCODE -ne 0) {throw 'Test compilation failed'}
    & $exe $server $client
    if ($LASTEXITCODE -ne 0) {throw 'Unit test failure'}
    $matrix=Join-Path $Output 'matchmatrix.exe'
    & $Zig cc -std=c11 -O2 -Werror -Wall -Wextra -fno-strict-aliasing -ffp-contract=off -o $matrix tests/matchmatrix.c -lbcrypt
    if ($LASTEXITCODE -ne 0) {throw 'FindEntities matrix compilation failed'}
    & $matrix
    if ($LASTEXITCODE -ne 0) {throw 'FindEntities matrix failed'}
    if ($LuaJIT) {
        & $LuaJIT tests/controller.lua
        if ($LASTEXITCODE -ne 0) {throw 'Lua controller tests failed'}
        & $LuaJIT -joff tests/controller.lua
        if ($LASTEXITCODE -ne 0) {throw 'Interpreted controller tests failed'}
    }
    if ($LuaRuntime) {
        $vm=(Resolve-Path -LiteralPath $LuaRuntime).Path
        if ((Get-FileHash -LiteralPath $vm).Hash -ne '02b0e173c623950fc4d54fc5575d3d70adf8c41e31b438d3279ddc3047cca046') {
            throw 'Provide the supported unmodified 3.6.1 deps/lua51DS.dll (ordinary VM).'
        }
        foreach ($case in @('physics114','packet114')) {
            $verifyExe=Join-Path $Output ($case+'.exe')
            $caseSource=Join-Path $PSScriptRoot ('tests/'+$case+'.c')
            & $Zig cc -std=c11 -municode -O2 -fno-strict-aliasing -ffp-contract=off -o $verifyExe $caseSource -lbcrypt
            if ($LASTEXITCODE -ne 0) {throw "Compilation failed for $case"}
            & $verifyExe $vm
            if ($LASTEXITCODE -ne 0) {throw "Checks failed for $case"}
        }
    }
} finally {
    Pop-Location
    $env:STARVEJIT_DST_WIN64_SCRIPTS_ZIP=$prev
}
