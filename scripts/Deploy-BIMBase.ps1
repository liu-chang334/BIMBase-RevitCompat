#requires -Version 5.1
<#
.SYNOPSIS
    将原生封装层和 C# 互操作层部署到 BIMBase KIT 2027 的 PLATFORM 目录。
.EXAMPLE
    .\scripts\Deploy-BIMBase.ps1 -WhatIf
.EXAMPLE
    .\scripts\Deploy-BIMBase.ps1 -InstallDir 'D:\Program Files (x86)\BIMBase KIT 2027'
#>
[CmdletBinding(SupportsShouldProcess)]
param(
    [string]$InstallDir = $env:BIMBASE_INSTALL_DIR,
    [string]$SourceDir
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Windows PowerShell 5.1 在 -WhatIf 下可能跳过 Get-FileHash 的路径解析。
function Get-DeploymentHash([string]$Path) {
    $stream = [IO.File]::OpenRead($Path)
    try { return (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
    finally { $stream.Dispose() }
}

if ([string]::IsNullOrWhiteSpace($SourceDir)) {
    $SourceDir = Join-Path $PSScriptRoot '..\build\bin\Release'
}
# 在 VS Code 终端以外运行时，尝试仓库所在盘的默认安装位置。
if ([string]::IsNullOrWhiteSpace($InstallDir)) {
    $InstallDir = Join-Path ([IO.Path]::GetPathRoot($PSScriptRoot)) 'Program Files (x86)\BIMBase KIT 2027'
}
foreach ($marker in 'BIMBase.exe', 'PLATFORM\BPApp.dll', 'ROOT\BPPlatform.dll', 'STRUCT\Struct_Model.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $InstallDir $marker) -PathType Leaf)) {
        throw "缺少 $marker，请用 -InstallDir 指定 BIMBase KIT 安装目录。当前路径为 $InstallDir"
    }
}
$destination = (Get-Item -LiteralPath (Join-Path $InstallDir 'PLATFORM')).FullName
$runId = Get-Date -Format 'yyyyMMdd-HHmmss-fffffff'
Write-Host "部署目录  $destination"

# 先检查两份产物，避免只部署其中一层。只处理指定的 DLL。
$changes = @()
foreach ($name in 'BIMBase.Revit.Native.dll', 'BIMBase.Revit.Interop.dll') {
    $path = Join-Path $SourceDir $name
    if (-not (Test-Path -LiteralPath $path -PathType Leaf) -or (Get-Item -LiteralPath $path).Length -eq 0) {
        throw "缺少有效产物 $path，请先成功构建 Native 和 Interop。"
    }
    $source = (Get-Item -LiteralPath $path).FullName
    if ($name -eq 'BIMBase.Revit.Interop.dll' -and
        -not [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($source)).Contains('.NETFramework,Version=v4.8')) {
        throw "互操作层版本不匹配。请先重新构建 .NET Framework 4.8 版 BIMBase.Revit.Interop。$source"
    }
    $target = Join-Path $destination $name
    $hash = Get-DeploymentHash $source
    $exists = Test-Path -LiteralPath $target -PathType Leaf
    if ($exists -and (Get-DeploymentHash $target) -eq $hash) {
        Write-Host "[跳过] $name 内容相同"
        continue
    }
    $action = if ($exists) { '更新' } else { '新增' }
    Write-Host "[$action] $source"
    $changes += [pscustomobject]@{
        Source = $source
        Target = $target
        Hash = $hash
        Exists = $exists
        Temp = "$target.$runId.tmp"
        Backup = "$target.$runId.bak"
    }
}

if ($changes.Count -eq 0) { return }
if (-not $PSCmdlet.ShouldProcess($destination, "部署 $($changes.Count) 个 DLL 并备份被替换的文件")) { return }
if (Get-Process -Name BIMBase -ErrorAction SilentlyContinue) {
    throw '请保存工程并关闭 BIMBase，再重新部署。'
}

$installed = @()
try {
    # 在目标目录暂存并校验整组文件，再逐个替换，避免跨卷移动。
    foreach ($item in $changes) {
        [IO.File]::Copy($item.Source, $item.Temp)
        if ((Get-DeploymentHash $item.Temp) -ne $item.Hash) {
            throw "暂存校验失败，源文件可能正在构建。$($item.Source)"
        }
    }
    foreach ($item in $changes) {
        if ($item.Exists) {
            [IO.File]::Replace($item.Temp, $item.Target, $item.Backup)
        } else {
            [IO.File]::Move($item.Temp, $item.Target)
        }
        $installed += $item
        if ((Get-DeploymentHash $item.Target) -ne $item.Hash) {
            throw "部署校验失败，文件为 $($item.Target)"
        }
    }
} catch {
    # 第二个 DLL 被占用等情况下，恢复本次已替换的文件，撤下本次新增的文件。
    foreach ($item in $installed) {
        try {
            if ($item.Exists) {
                [IO.File]::Replace($item.Backup, $item.Target, $item.Temp)
            } else {
                [IO.File]::Move($item.Target, $item.Temp)
            }
        } catch {
            Write-Warning "自动恢复失败，请检查 $($item.Target) 和备份 $($item.Backup)。$($_.Exception.Message)"
        }
    }
    throw
} finally {
    foreach ($item in $changes) {
        if (Test-Path -LiteralPath $item.Temp -PathType Leaf) {
            Remove-Item -LiteralPath $item.Temp -ErrorAction Continue
        }
    }
}

foreach ($item in $installed) {
    Write-Host "[已校验] $($item.Target)"
    if ($item.Exists) { Write-Host "[备份] $($item.Backup)" }
}
Write-Host "部署完成，更新 $($installed.Count) 个 DLL，跳过 $(2 - $installed.Count) 个。"
