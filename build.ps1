param(
    [string]$Zig = $env:FL_ZIG,
    [string]$BuildDir = (Join-Path $PSScriptRoot 'out'),
    [ValidateRange(1,64)][int]$Jobs = 5,
    [switch]$RunTests
)
$ErrorActionPreference='Stop'
$oldPath=$env:Path
try {
    $compiler=$env:DSTFAST_TOOLS
    if ($compiler) {
        if (!(Test-Path -LiteralPath $compiler -PathType Container)) { throw "DSTFAST_TOOLS directory not found: $compiler" }
        $env:Path="$compiler;$oldPath"
    }
    if (!$Zig) { $Zig=(Get-Command zig.exe -CommandType Application).Source }
    $Zig=(Resolve-Path -LiteralPath $Zig).Path.Replace('\','/')
    $build=[IO.Path]::GetFullPath($BuildDir).Replace('\','/')
    $testFlag=if ($RunTests) { 'ON' } else { 'OFF' }
    cmake.exe -S "$PSScriptRoot" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ "-DFL_ZIG:FILEPATH=$Zig" "-DFL_LOADING_TESTS=$testFlag"
    if($LASTEXITCODE){ throw 'Configuration failed' }
    cmake.exe --build "$build" --parallel $Jobs
    if($LASTEXITCODE){ throw 'Build failed' }
    if ($RunTests) {
        ctest.exe --test-dir "$build" --output-on-failure
        if($LASTEXITCODE){ throw 'RAM loader tests failed' }
    }
    cmake.exe --install "$build" --prefix "$build/stage"
    if($LASTEXITCODE){ throw 'Install failed' }
    Get-ChildItem -LiteralPath "$build/stage/mods" -File -Filter '*.dll' -Recurse | Get-FileHash
} finally { $env:Path=$oldPath }

