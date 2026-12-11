param(
    [ValidateSet("amd64", "x86")]
    [string]$Arch = "amd64"
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$Source = Join-Path $Root "sdk"
$Build = Join-Path $Source $(if ($Arch -eq "x86") { "build-x86" } else { "build" })
$CompilerName = if ($Arch -eq "x86") { "i686-w64-mingw32-g++.exe" } else { "g++.exe" }

$Compiler = Get-Command $CompilerName -ErrorAction SilentlyContinue
if (-not $Compiler) {
    throw "$CompilerName not found; install the matching MSYS2/MinGW toolchain and put its bin directory on PATH."
}

$CompilerPath = $Compiler.Source
cmake -S $Source -B $Build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_COMPILER=$CompilerPath"
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

cmake --build $Build
if ($LASTEXITCODE -ne 0) { throw "cmake build failed" }

$Library = Join-Path $Build "bin/otl_sdk.dll"
if (-not (Test-Path $Library)) {
    $Library = Join-Path $Build "bin/libotl_sdk.so"
}
if (-not (Test-Path $Library)) {
    throw "shared library was not produced under $Build/bin"
}

Write-Host "Built: $Library"
