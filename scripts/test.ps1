param(
    [ValidateSet("amd64", "x86")]
    [string]$Arch = "amd64"
)

$ErrorActionPreference = "Stop"

& (Join-Path $PSScriptRoot "build.ps1") -Arch $Arch
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$Root = Split-Path -Parent $PSScriptRoot
$BuildName = if ($Arch -eq "x86") { "build-x86" } else { "build" }
$BuildDir = Join-Path $Root "sdk\$BuildName"
if ($Arch -eq "x86") {
    $env:OTL_SDK_LIB = Join-Path $BuildDir "bin\otl_sdk.dll"
}
& (Join-Path $BuildDir "bin\otl_endpoint_test.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $BuildDir "bin\otl_objects_test.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $BuildDir "bin\otl_example_c.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $BuildDir "bin\otl_example_cpp.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& (Join-Path $BuildDir "bin\otl_example_cpp_shared.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $BuildDir "bin\otl_huafei_frame_test.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $BuildDir "bin\otl_example_huafei_c.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $BuildDir "bin\otl_example_huafei.exe")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$env:PYTHONPATH = (Join-Path $Root "sdk\python")
python (Join-Path $Root "sdk\examples\python\otl_demo.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

python (Join-Path $Root "sdk\examples\python\camera_telemetry_demo.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python (Join-Path $Root "sdk\examples\python\huafei_demo.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Push-Location $Root
try {
    $previous = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $output = cmd /c "python -m unittest discover -s tests -v 2>&1"
    $testExit = $LASTEXITCODE
    $ErrorActionPreference = $previous
    $output | Write-Host
    exit $testExit
} finally {
    Pop-Location
}


