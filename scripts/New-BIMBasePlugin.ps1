#requires -Version 5.1
<#
.SYNOPSIS
    按项目名称生成同一份 .plugin，分别写入插件项目目录和 BIMBase 注册目录。
.EXAMPLE
    .\scripts\New-BIMBasePlugin.ps1 ApiTestHost
.EXAMPLE
    .\scripts\New-BIMBasePlugin.ps1 -PluginName CreateBeamsColumnsBraces -WhatIf
.EXAMPLE
    .\scripts\New-BIMBasePlugin.ps1 CreateBeamsColumnsBraces
#>
[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory, Position = 0)]
    [Alias('Name')]
    [ValidatePattern('^[\p{L}\p{Nd}_][\p{L}\p{Nd}_.-]{0,126}$')]
    [string]$PluginName,
    [string]$PluginDir = "$env:ProgramData\PKPM\BIMBase\Plugins\Pro\V1.6\c#plugin",
    [string]$EntryAssembly,
    [guid]$PluginId = [guid]::Empty
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Read-BIMBaseManifest([string]$Path) {
    $xml = [System.Xml.XmlDocument]::new()
    $xml.XmlResolver = $null
    $xml.PreserveWhitespace = $true
    $xml.Load($Path)
    if ($xml.SelectNodes('/BIMBasePlugins/Plugin').Count -ne 1) {
        throw "配置中应仅有一个 Plugin 节点。$Path"
    }
    return $xml
}

$root = Split-Path -Parent $PSScriptRoot
$projectDir = if ($PluginName -eq 'ApiTestHost') {
    Join-Path $root 'tests\ApiTestHost'
} else {
    Join-Path $root "examples\$PluginName"
}
if ($PluginName -eq 'Template' -or !(Test-Path -LiteralPath "$projectDir\$PluginName.csproj" -PathType Leaf)) {
    throw "请指定 ApiTestHost 或 examples 下已有的同名示例工程。$PluginName"
}
$PluginName = (Get-Item -LiteralPath $projectDir).Name
if ([string]::IsNullOrWhiteSpace($EntryAssembly)) {
    $EntryAssembly = Join-Path $root "build\bin\Release\$PluginName.dll"
}
if (!(Test-Path -LiteralPath $EntryAssembly -PathType Leaf)) {
    throw "找不到入口 DLL，请先编译示例或用 -EntryAssembly 指定已编译的入口。$EntryAssembly"
}
$dll = (Get-Item -LiteralPath $EntryAssembly).FullName
if ([IO.Path]::GetExtension($dll) -ne '.dll' -or
    ![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dll)).Contains('.NETFramework,Version=v4.8')) {
    throw "需要 .NET Framework 4.8 的入口 DLL。$dll"
}

$PluginDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($PluginDir)
$template = Join-Path $PluginDir 'Template.plugin'
$seed = Join-Path $PSScriptRoot 'Template.plugin'
$installTemplate = !(Test-Path -LiteralPath $template -PathType Leaf)
$xml = if ($installTemplate) { Read-BIMBaseManifest $seed } else { Read-BIMBaseManifest $template }
$plugin = $xml.SelectSingleNode('/BIMBasePlugins/Plugin')
foreach ($field in 'Name','Description','VendorId','PluginId','PluginSDKVersion','PluginVersion',
                   'EntryAssembly','SchemaPath','SchemaVersion','ActionChDomainKeys','LoadStatus') {
    if ($plugin.SelectNodes($field).Count -ne 1) { throw "模板中需要一个 $field 节点。" }
}
if ($plugin.SelectSingleNode('LoadStatus').InnerText -ne 'false') {
    throw "请将模板的 LoadStatus 保持为 false，避免 BIMBase 加载模板。$template"
}

$registered = Join-Path $PluginDir "$PluginName.plugin"
$local = Join-Path $projectDir "$PluginName.plugin"
# 优先沿用注册目录中的 ID，其次沿用插件项目中的 ID。新插件可传入已申请的 ID。
foreach ($file in $registered, $local) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { continue }
    $previous = (Read-BIMBaseManifest $file).SelectSingleNode('/BIMBasePlugins/Plugin')
    if ($previous.SelectSingleNode('Name').InnerText -ne $PluginName) {
        throw "已有配置的插件名不匹配，已停止写入。$file"
    }
    if ($PluginId -eq [guid]::Empty) {
        $PluginId = [guid]$previous.SelectSingleNode('PluginId').InnerText
    }
}
if ($PluginId -eq [guid]::Empty) {
    $PluginId = [guid]::NewGuid()
    Write-Warning "新建本地测试 ID $PluginId。正式注册可用 -PluginId 指定已申请的 ID。"
}

$plugin.SelectSingleNode('Name').InnerText = $PluginName
$description = $plugin.SelectSingleNode('Description')
$description.InnerText = $description.InnerText.Replace('{PluginName}', $PluginName)
$plugin.SelectSingleNode('PluginId').InnerText = $PluginId.ToString()
$plugin.SelectSingleNode('EntryAssembly').InnerText = $dll
$plugin.SelectSingleNode('LoadStatus').InnerText = 'true'
$content = $xml.OuterXml
$bytes = [Text.Encoding]::UTF8.GetBytes($content)

Write-Host "EntryAssembly  $dll"
Write-Host "PluginId       $PluginId"
$changes = @()
foreach ($file in $local, $registered) {
    if ([IO.File]::Exists($file) -and [IO.File]::ReadAllText($file) -ceq $content) {
        Write-Host "[跳过] $file"
    } else {
        $changes += $file
    }
}
if (!$installTemplate -and !$changes.Count) { return }
if (!$PSCmdlet.ShouldProcess("$local, $registered", '生成并同步插件配置，备份被替换的文件，缺少模板时安装模板')) { return }

if ($installTemplate) {
    [IO.Directory]::CreateDirectory($PluginDir) | Out-Null
    [IO.File]::Copy($seed, $template)
    Write-Host "[模板] $template"
}

# 先在各自目标目录暂存，再替换。备份用 .bak 后缀，避免被宿主当作插件扫描。
$runId = Get-Date -Format 'yyyyMMdd-HHmmss-fffffff'
$written = @()
try {
    foreach ($file in $changes) {
        [IO.File]::WriteAllBytes("$file.$runId.tmp", $bytes)
    }
    foreach ($file in $changes) {
        $temp = "$file.$runId.tmp"
        $backup = "$file.$runId.bak"
        if ([IO.File]::Exists($file)) {
            [IO.File]::Replace($temp, $file, $backup)
            Write-Host "[备份] $backup"
        } else {
            [IO.File]::Move($temp, $file)
        }
        $written += $file
        if ([IO.File]::ReadAllText($file) -cne $content) { throw "配置写入校验失败。$file" }
        Write-Host "[已生成] $file"
    }
} catch {
    foreach ($file in $written) {
        $backup = "$file.$runId.bak"
        if ([IO.File]::Exists($backup)) {
            [IO.File]::Replace($backup, $file, "$file.$runId.tmp")
        } else {
            [IO.File]::Move($file, "$file.$runId.tmp")
        }
    }
    throw
} finally {
    foreach ($file in $changes) {
        [IO.File]::Delete("$file.$runId.tmp")
    }
}
