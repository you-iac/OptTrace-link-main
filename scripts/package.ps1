param(
    [ValidateSet("amd64", "x86")]
    [string]$Arch = "amd64"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Version = "0.8.0"
$Build = Join-Path $Root "sdk\build"
$Dist = Join-Path $Root "dist\otl-sdk-$Version"
$Utf8 = New-Object System.Text.UTF8Encoding $false

& (Join-Path $PSScriptRoot "build.ps1") -Arch $Arch
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (Test-Path $Dist) { Remove-Item $Dist -Recurse -Force }
cmake --install $Build --prefix $Dist
if ($LASTEXITCODE -ne 0) { throw "cmake --install failed" }

# Package README describes the distribution layout (not the repo layout).
$Share = Join-Path $Dist "share\otl-sdk"
Copy-Item (Join-Path $PSScriptRoot "package_readme.md") (Join-Path $Dist "README.md") -Force
Copy-Item (Join-Path $Root "sdk\LICENSE.txt") (Join-Path $Dist "LICENSE.txt") -Force

$Docs = Join-Path $Share "docs"
Get-ChildItem $Docs -Filter "*.md" | ForEach-Object {
    $body = [System.IO.File]::ReadAllText($_.FullName)
    $body = $body.Replace("../../DOC/protocol/", "../protocol/")
    $body = $body.Replace("](../README.md)", "](../../../README.md)")
    $body = $body.Replace("](../examples/", "](../../../examples/")
    [System.IO.File]::WriteAllText($_.FullName, $body, $Utf8)
}

$Examples = Join-Path $Dist "examples"
New-Item -ItemType Directory -Force $Examples | Out-Null
Copy-Item (Join-Path $Root "sdk\examples\c") $Examples -Recurse
Copy-Item (Join-Path $Root "sdk\examples\cpp") $Examples -Recurse
Copy-Item (Join-Path $Root "sdk\examples\python") $Examples -Recurse
Copy-Item (Join-Path $Root "sdk\examples\drone") $Examples -Recurse
Copy-Item (Join-Path $Root "sdk\examples\host") $Examples -Recurse

# Example links assume the repo layout; repoint them at the packaged docs.
foreach ($name in @("drone", "host")) {
    $readme = Join-Path $Dist "examples\$name\README.md"
    if (Test-Path $readme) {
        $body = [System.IO.File]::ReadAllText($readme)
        $body = $body.Replace("../../docs/", "../../share/otl-sdk/docs/")
        [System.IO.File]::WriteAllText($readme, $body, $Utf8)
    }
}

# Python package (import otl_sdk; demo: examples\drone\drone_demo.py)
$PythonPkg = Join-Path $Dist "python\otl_sdk"
New-Item -ItemType Directory -Force $PythonPkg | Out-Null
Copy-Item (Join-Path $Root "sdk\python\otl_sdk\__init__.py") $PythonPkg

$Commit = (git -C $Root rev-parse --short HEAD 2>$null)
$Tag = (git -C $Root describe --tags --exact-match 2>$null)
if (-not $Commit) { $Commit = "unknown" }
if (-not $Tag) { $Tag = "-" }

$Built = [System.DateTime]::Now.ToString("yyyy-MM-dd HH:mm:ss")
$VersionText = @"
OTL SDK $Version
Protocol: OTL/1 v0.7
Built: $Built
Architecture: $Arch
Commit: $Commit
Tag: $Tag
"@
[System.IO.File]::WriteAllText((Join-Path $Dist "VERSION.txt"), $VersionText, $Utf8)

# 可选：设置 OTL_SIGN_THUMBPRINT 后对 DLL 签名；未设置时生成未签名构建
if ($env:OTL_SIGN_THUMBPRINT) {
    & (Join-Path $PSScriptRoot "sign.ps1") -File (Join-Path $Dist "bin\otl_sdk.dll")
    if ($LASTEXITCODE -ne 0) { throw "签名失败" }
} else {
    Write-Host "WARN: otl_sdk.dll 未签名（需要代码签名证书时设置 OTL_SIGN_THUMBPRINT）"
}

# SHA256 清单（含包内全部文件，排除清单自身）
$Manifest = Join-Path $Dist "SHA256SUMS.txt"
$Lines = Get-ChildItem $Dist -Recurse -File | Where-Object { $_.FullName -ne $Manifest } |
    Sort-Object FullName | ForEach-Object {
        $rel = $_.FullName.Substring($Dist.Length + 1).Replace('\', '/')
        $hash = (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower()
        "$hash  $rel"
    }
[System.IO.File]::WriteAllLines($Manifest, $Lines, $Utf8)

$Zip = Join-Path $Root "dist\otl-sdk-$Version.zip"
if (Test-Path $Zip) { Remove-Item $Zip -Force }
Compress-Archive -Path $Dist -DestinationPath $Zip
$ZipHash = (Get-FileHash $Zip -Algorithm SHA256).Hash.ToLower()
[System.IO.File]::WriteAllText($Zip + ".sha256", $ZipHash + "  " + (Split-Path -Leaf $Zip) + [Environment]::NewLine, $Utf8)

Write-Host "Package: $Dist"
Write-Host "Zip:     $Zip"
