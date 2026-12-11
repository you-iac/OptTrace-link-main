# 启动脚本：自动创建 venv、安装依赖并运行（PowerShell）
$ErrorActionPreference = "Stop"
$ToolDir = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $ToolDir

if (-not (Test-Path ".venv\Scripts\python.exe")) {
    Write-Host "首次运行：创建虚拟环境 ..."
    py -3.14 -m venv .venv
    if (-not $?) { throw "创建 venv 失败，请确认已安装 Python 3.14（py 启动器可用）" }
    & ".venv\Scripts\python.exe" -m pip install -r requirements.txt
}

& ".venv\Scripts\python.exe" main.py
