#requires -Version 5.1
<#
.SYNOPSIS
    仅编译测试用例并发布到常驻插件旁边。BIMBase 可保持打开。
.EXAMPLE
    .\scripts\Build-ApiTests.ps1
#>
[CmdletBinding()]
param([string]$BuildDir)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (!$BuildDir) { $BuildDir = Join-Path $root 'build' }
$build = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDir)
$bin = Join-Path $build 'bin\Release'
$interop = Join-Path $bin 'BIMBase.Revit.Interop.dll'
$target = Join-Path $bin 'ApiTests.dll'
$project = Join-Path $root 'tests\ApiTests\ApiTests.csproj'
foreach ($item in $interop, (Join-Path $bin 'ApiTestHost.dll')) {
    if (![IO.File]::Exists($item)) { throw "缺少 $item，请先运行 scripts\Install-ApiTestHost.ps1。" }
}
if (![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($interop)).Contains('.NETFramework,Version=v4.8')) {
    throw 'ApiTests 需要 net48 的 Interop，请重新构建并部署底层 DLL。'
}

# 独立的中间目录和输出目录，不构建或覆盖正在使用的宿主及底层 DLL。
$work = Join-Path $build 'api-tests'
$stage = Join-Path $work 'publish'
$source = Join-Path $stage 'ApiTests.dll'
[IO.Directory]::CreateDirectory($work) | Out-Null
$lock = [IO.File]::Open((Join-Path $work 'publish.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
try {
    & dotnet build $project --configuration Release --artifacts-path (Join-Path $work 'dotnet') --output $stage "-p:BIMBaseInteropAssembly=$interop" --nologo
    if ($LASTEXITCODE -ne 0) { throw '用例编译失败，未发布。请修复并重新编译，BRR 仍会使用上一次成功发布的版本。' }

    $hash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    if ([IO.File]::Exists($target) -and (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -eq $hash) {
        Write-Host "[未变化] $target"
    } else {
        # 同卷替换，测试宿主只会读到完整的旧版本或新版本。
        $temp = Join-Path $work 'ApiTests.next.dll'
        [IO.File]::Copy($source, $temp, $true)
        if ([IO.File]::Exists($target)) {
            [IO.File]::Replace($temp, $target, (Join-Path $work 'ApiTests.previous.dll'))
        } else {
            [IO.File]::Move($temp, $target)
        }
        if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $hash) { throw "发布校验失败。$target" }
        Write-Host "[已发布] $target"
    }
    Write-Host "DLL $($hash.Substring(0, 12))    BIMBase 中输入 BRT 选择用例，或 BRR 重复上次测试。"
} finally {
    $lock.Dispose()
}
