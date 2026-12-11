param(
    [Parameter(Mandatory = $true)][string]$File,
    [string]$Thumbprint = $env:OTL_SIGN_THUMBPRINT,
    [string]$TimestampUrl = "http://timestamp.digicert.com"
)
$ErrorActionPreference = "Stop"
if (-not $Thumbprint) { throw "未设置 OTL_SIGN_THUMBPRINT（代码签名证书指纹）" }
$signTool = Get-Command signtool.exe -ErrorAction SilentlyContinue
if (-not $signTool) {
    $candidates = Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin" -Recurse -Filter signtool.exe -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending
    if ($candidates) { $signTool = $candidates[0] } else { throw "未找到 signtool.exe（Windows SDK）" }
}
$exe = if ($signTool -is [System.Management.Automation.CommandInfo]) { $signTool.Source } else { $signTool.FullName }
& $exe sign /sha1 $Thumbprint /fd SHA256 /tr $TimestampUrl /td SHA256 $File
if ($LASTEXITCODE -ne 0) { throw "signtool sign failed: $LASTEXITCODE" }
& $exe verify /pa $File
if ($LASTEXITCODE -ne 0) { throw "signtool verify failed: $LASTEXITCODE" }
Write-Host "Signed: $File"