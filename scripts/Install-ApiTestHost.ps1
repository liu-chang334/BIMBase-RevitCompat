#requires -Version 5.1
<#
.SYNOPSIS
    首次安装或更新 API 测试环境。保存工程并关闭 BIMBase 后运行。
.EXAMPLE
    .\scripts\Install-ApiTestHost.ps1
#>
[CmdletBinding()]
param(
    [string]$BuildDir,
    [string]$SdkRoot = $env:BIMBASE_SDK_ROOT,
    [string]$InstallDir = $env:BIMBASE_INSTALL_DIR
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (!$BuildDir) { $BuildDir = Join-Path $root 'build' }
$drive = [IO.Path]::GetPathRoot($root)
if (!$SdkRoot) { $SdkRoot = Join-Path $drive 'Kit' }
if (!$InstallDir) { $InstallDir = Join-Path $drive 'Program Files (x86)\BIMBase KIT 2027' }
if (Get-Process -Name BIMBase -ErrorAction SilentlyContinue) {
    throw '请先保存工程并关闭 BIMBase。若仅修改了测试用例，可直接运行 Build-ApiTests.ps1。'
}
if (!(Test-Path -LiteralPath (Join-Path $InstallDir 'PLATFORM\BPLevelDataModule.dll') -PathType Leaf)) {
    throw "找不到统一标高模块，请核对 BIMBase KIT 2027 安装路径。$InstallDir"
}

$build = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDir)
$bin = Join-Path $build 'bin\Release'
& cmake -S $root -B $build -A x64 "-DBIMBASE_SDK_ROOT=$SdkRoot" "-DBIMBASE_INSTALL_DIR=$InstallDir" -DBUILD_INTEROP=ON -DBUILD_API_TESTS=ON -DINTEROP_TARGET_FRAMEWORK=net48
if ($LASTEXITCODE -ne 0) { throw 'API 测试工程配置失败。' }
& cmake --build $build --config Release --target ApiTestHost
if ($LASTEXITCODE -ne 0) { throw 'API 测试工程构建失败，未部署。' }

& (Join-Path $PSScriptRoot 'Deploy-BIMBase.ps1') -SourceDir $bin -InstallDir $InstallDir
& (Join-Path $PSScriptRoot 'New-BIMBasePlugin.ps1') -PluginName ApiTestHost -EntryAssembly (Join-Path $bin 'ApiTestHost.dll')
Write-Host 'API 测试宿主已就绪。请打开 BIMBase 测试工程，在命令栏输入 BRT。'
