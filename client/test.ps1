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
    $cpuExe=Join-Path $Output 'cpu_split.exe'
    & $Zig cc -std=c11 -O2 -Werror -Wall -Wextra -o $cpuExe tests/cpu_split.c
    if ($LASTEXITCODE -ne 0) {throw 'CPU test compilation failed'}
    & $cpuExe
    if ($LASTEXITCODE -ne 0) {throw 'CPU selection or restore failure'}
    if ($LuaJIT) {
        & $LuaJIT tests/cpu_split.lua client
        if ($LASTEXITCODE -ne 0) {throw 'CPU option test failed'}
        & $LuaJIT -joff tests/cpu_split.lua client
        if ($LASTEXITCODE -ne 0) {throw 'CPU option interpreter test failed'}
    }
    $exe=Join-Path $Output 'fl_unit.exe'
    & $Zig cc -std=c11 -DFL_BUNDLED_LOADING -municode -O2 -Werror -Wall -Wextra -fno-strict-aliasing -ffp-contract=off -o $exe tests/unit.c
    if ($LASTEXITCODE -ne 0) {throw 'Test compilation failed'}
    & $exe $server $client
    if ($LASTEXITCODE -ne 0) {throw 'Unit test failure'}
    $matrix=Join-Path $Output 'matchmatrix.exe'
    & $Zig cc -std=c11 -O2 -Werror -Wall -Wextra -fno-strict-aliasing -ffp-contract=off -o $matrix tests/matchmatrix.c
    if ($LASTEXITCODE -ne 0) {throw 'FindEntities matrix compilation failed'}
    & $matrix
    if ($LASTEXITCODE -ne 0) {throw 'FindEntities matrix failed'}
    if ($LuaJIT) {
        & $LuaJIT tests/bloom_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "Adaptive bloom controller tests failed"}
        & $LuaJIT -joff tests/bloom_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "Adaptive bloom interpreted tests failed"}
        & $LuaJIT tests/storm_overlay.lua
        if ($LASTEXITCODE) { throw "Storm HUD test failed" }
        & $LuaJIT -joff tests/storm_overlay.lua
        if ($LASTEXITCODE) { throw "Storm HUD interpreter test failed" }
        & $LuaJIT tests/r3_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "R3 controller tests failed"}
        & $LuaJIT -joff tests/r3_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "R3 interpreted controller tests failed"}
        & $LuaJIT tests/mesh_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "Mesh controller tests failed"}
        & $LuaJIT -joff tests/mesh_controller.lua
        if ($LASTEXITCODE -ne 0) {throw "Mesh interpreted tests failed"}
        & $LuaJIT tests/wildrender111.lua
        if ($LASTEXITCODE -ne 0) {throw 'WildRender ownership checks failed'}
        & $LuaJIT -joff tests/wildrender111.lua
        if ($LASTEXITCODE -ne 0) {throw 'Interpreted WildRender ownership checks failed'}
        & $LuaJIT tests/profile_fallback.lua
        if ($LASTEXITCODE -ne 0) {throw 'Unknown profile fallback failure'}
        & $LuaJIT -joff tests/profile_fallback.lua
        if ($LASTEXITCODE -ne 0) {throw 'Interpreted profile fallback failure'}
        & $LuaJIT tests/workshop_prewarm.lua
        if ($LASTEXITCODE -ne 0) {throw 'Workshop prewarm checks failed'}
        & $LuaJIT -joff tests/workshop_prewarm.lua
        if ($LASTEXITCODE -ne 0) {throw 'Interpreted workshop prewarm checks failed'}
        & $LuaJIT tests/loading.lua
        if ($LASTEXITCODE -ne 0) {throw 'Client/server loading checks failed'}
        & $LuaJIT -joff tests/loading.lua
        if ($LASTEXITCODE -ne 0) {throw 'Interpreted loading checks failed'}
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
