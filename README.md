# BIMBase Revit 插件迁移

以 Revit SDK 示例源码为参照，用 BIMBase 的 C# API 重写操作流程和建模逻辑。验收时对照输入、几何、楼层、截面和撤销结果。BIMBase 端无需加载原 Revit DLL、`.addin`、`RevitAPI.dll` 或 `RevitAPIUI.dll`。

已完成构建时，可直接查看 [PowerShell 脚本使用指南](#powershell-脚本使用指南)。

## 在 BIMBase 中快速验证 API

新增一个接口用例，只需在 [tests/ApiTests](tests/ApiTests/) 下添加带 `[ApiTest]` 的 `.cs` 文件。常驻插件 [ApiTestHost](tests/ApiTestHost/) 负责管理和运行用例。完整流程见 [API 测试指南](docs/ApiTests.md)。

1. 首次安装或修改了 Native、Interop、ApiTestHost 时，保存工程并关闭 BIMBase，在仓库根目录运行 `powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Install-ApiTestHost.ps1`。
2. 打开可编辑的**测试工程副本**，输入 `BRT`，选中 `DB.Level.Create` 并运行。每次成功都会在当前工程中保留一条统一标高。
3. 仅修改用例时，保持 BIMBase 打开，运行 `powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Build-ApiTests.ps1`。发布成功后，输入 `BRR` 重跑，或用 `BRT` 选择新增用例。

## 接入梁柱支撑示例

[CreateBeamsColumnsBraces](docs/CreateBeamsColumnsBraces.md) 在 .NET Framework 4.8 下包含 [BIMBase 入口](examples/CreateBeamsColumnsBraces/Host/FrameApplication.cs)、[三个命令](examples/CreateBeamsColumnsBraces/Host/Commands.cs)、[框架参数与预览](examples/CreateBeamsColumnsBraces/UI/FrameDialog.cs)和[支撑管理](examples/CreateBeamsColumnsBraces/UI/BraceDialog.cs)。

1. 关闭 BIMBase，按[手动构建](#手动构建)生成 Release 版。**当前 C ABI 为 v6，新增[点式竖直结构柱](references/04Revit与BIMBase结构建模对比及封装设计记录.md#231-点式竖直结构柱)。新版 Interop 需要配套的 Native，宿主需提供 `BPLevelDataModule.dll` 和 `PBCommonAxisManager.dll`。**
2. [部署两个底层 DLL](#部署底层-dll)，再[生成插件配置](#生成并同步插件配置)。已有配置启用且 `EntryAssembly` 已指向 `build\bin\Release\CreateBeamsColumnsBraces.dll` 时，可沿用原配置。
3. 重启 BIMBase，打开可编辑的结构工程，在「快速框架模型 · BIMBase → 框架生成」使用下列命令。

| 按钮 | 命令栏 | 功能 |
| --- | --- | --- |
| 生成梁柱支撑框架 | `CBCB` 或 `BRCreateBeamsColumnsBraces` | 默认 2 × 2 柱网、6096 mm 轴距、1 层。生成 4 柱、4 梁、8 支撑 |
| 生成梁柱框架 | `BRCreateBeamsColumns` | 相同柱网，仅生成柱和梁 |
| 批量管理支撑 | `BRManageFrameBraces` | 补齐、修改、删除全部或只保留外围支撑 |

两个生成命令共用框架标记。再次生成时需确认替换数量，参考工程使用相同标记的构件也在范围内。旧版未标记构件会保留。**批量修改和删除面向全工程独立支撑，包括手工创建的支撑，排除桁架支撑。** 请在测试工程中核对预览数量后再确认。

## 底层工程

| 层 | 入口 | 职责 |
| --- | --- | --- |
| C# 互操作层 | [DB.Transaction](managed/BIMBase.Revit.Interop/DB/Transaction.cs) · [DB.Document](managed/BIMBase.Revit.Interop/DB/Document.cs) · [Creation.Document](managed/BIMBase.Revit.Interop/Creation/Document.cs) | `BIMBase.Structure` 下的类型按 SDK 命名空间拆分。[Interop](managed/BIMBase.Revit.Interop/Interop/) 目录集中维护原生入口声明。 |
| C++ 封装层 | [C ABI](native/include/bimbase_revit.h) · [导出入口](native/src/abi/) · [建模事务](native/src/application/) · [建模规则](native/src/model/) · [KIT 适配](native/src/kit/) | 按事务暂存柱、梁和支撑，提交时复核工程并在同一撤销组内写入。详见[原生层分工](references/04Revit与BIMBase结构建模对比及封装设计记录.md#22-原生封装层文件职责)。 |

开发入口为 [SKILL.md](SKILL.md)。查看已有重载及对应源码，请查阅 [05 已追踪 Revit 接口清单](references/05已追踪Revit接口清单.md)。

原生类、候选映射和实现细节分别见 [02 原生头解析](references/02结构模块原生头解析.md)、[03 接口封装清单](references/03BIMBase结构模块-Revit2027接口封装清单.md) 和 [04 设计记录与文件路由](references/04Revit与BIMBase结构建模对比及封装设计记录.md#2-架构与文件路由)。梁柱支撑示例见[建模接口映射](docs/CreateBeamsColumnsBraces.md#interop-与-native-接口)。

### LibraryImport 与 .NET Framework 4.8

[微软的 LibraryImport 源生成器](https://learn.microsoft.com/zh-cn/dotnet/standard/native-interop/pinvoke-source-generation)从 .NET 7 起内置于现代 .NET。为保持 BIMBase 的 `net48` 运行环境，[互操作工程](managed/BIMBase.Revit.Interop/BIMBase.Revit.Interop.csproj)在编译时从当前 SDK 的 `Microsoft.NETCore.App.Ref` 加载该生成器，使用[兼容特性](managed/BIMBase.Revit.Interop/LibraryImportAttribute.net48.cs)和生成器的转发模式。CLR 负责执行生成的 P/Invoke，事务名由 C# 显式编码为 UTF-8。该方案依赖 SDK 自带的生成器和转发选项，升级 SDK 时需重新验证。无需向 BIMBase 部署生成器。可选的 `net10.0-windows` 构建直接使用框架内置的特性和 UTF-8 封送。

VS Code 加载 `net48` 工程时，MSBuild 会把生成器和依赖复制到 `obj/InteropAnalyzers/<版本>/`，供 C# Dev Kit 作为项目分析器加载。这样可避免编辑器把它们归入项目未引用的现代 .NET 框架包，导致 `LibraryImport` 方法显示 `CS8795`。正常构建直接使用 SDK 中的原件。

## 手动构建

目标环境为 Windows x64 和 BIMBase KIT 2027（ChangeSet_75971）。需要 CMake、匹配生成器的 MSVC x64 与 MFC、BIMBase Kit 的 Release 导入库、.NET Framework 4.8 Targeting Pack 和支持 C# 12 的 .NET SDK。本机使用 Visual Studio 2026。配置时选择 `net48`。

`BIMBASE_SDK_ROOT` 指向原生 SDK。`BIMBASE_INSTALL_DIR` 指向含 `PLATFORM` 的软件安装目录，示例引用其中的 `BIMBaseNet.dll`、`BIMBaseNet.UI.dll` 和 `BIMBaseNet.Geometries.dll`，由宿主提供运行时文件。可在配置命令中加 `"-DBIMBASE_INSTALL_DIR=D:/Program Files (x86)/BIMBase KIT 2027"`，默认查找仓库所在盘的同名路径。可选的 `net10.0-windows` 构建仅供类库调用，不包含 KIT 2027 的命令入口。

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DBIMBASE_SDK_ROOT=D:/Kit -DBUILD_INTEROP=ON -DBUILD_EXAMPLES=ON -DINTEROP_TARGET_FRAMEWORK=net48
cmake --build build --config Release
```

输出目录为 `build/bin/Release/`。单独构建 API 测试宿主、初始用例及其依赖，使用 `cmake --build build --config Release --target ApiTestHost`。梁柱支撑示例的目标为 `CreateBeamsColumnsBraces`。仅保留两层 DLL 时配置 `-DBUILD_EXAMPLES=OFF -DBUILD_API_TESTS=OFF`，只构建 Native 时配置 `-DBUILD_INTEROP=OFF`。

## 新增测试插件

[主 CMakeLists.txt](CMakeLists.txt) 通过 `add_subdirectory(examples)` 引入[测试插件清单](examples/CMakeLists.txt)。清单中每行 `include` 对应一个插件，插件目录内只需维护自己的 `.cmake`、同名 `.csproj` 和源码。以下以 `FrameBuilder` 为例。

1. 在 [examples/CMakeLists.txt](examples/CMakeLists.txt) 增加一行 `include(FrameBuilder/FrameBuilder.cmake)`。
2. 在 `examples/FrameBuilder/` 放入 `FrameBuilder.csproj` 和 C# 源文件。可参考[现有示例工程](examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.csproj)。[Directory.Build.props](examples/Directory.Build.props) 统一设置目标框架、x64 和 Interop 引用。
3. 在 `examples/FrameBuilder/FrameBuilder.cmake` 中写入 `bimbase_add_example(FrameBuilder FrameBuilder.cs)`，按需列出其他源文件。源文件路径相对于该 `.cmake` 所在目录。参见[梁柱斜撑插件配置](examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cmake)和[公用构建函数](cmake/BIMBaseManaged.cmake)。CMake 文件列表用于 IDE 展示，C# 编译项由各自的 SDK 项目管理。
4. 重新配置后可构建 `FrameBuilder` 目标。Native 和 Interop 会按依赖顺序先构建，多个示例可以并行生成。

## PowerShell 脚本使用指南

使用 Windows PowerShell 5.1 或更高版本。先完成 [Release 构建](#手动构建)，确认托管程序集以 .NET Framework 4.8 为目标。保存工程并关闭 BIMBase，然后在 PowerShell 中进入仓库根目录。

```powershell
Set-Location -LiteralPath 'D:\work\BIMBase-RevitCompat'
```

首次部署按下表顺序执行。日后只需运行对应改动的脚本。两份脚本都支持 `-WhatIf`，预览时会检查输入文件和目标路径，不写入文件。

| 顺序 | 脚本 | 何时执行 | 写入内容 |
| --- | --- | --- | --- |
| 1 | [Deploy-BIMBase.ps1](scripts/Deploy-BIMBase.ps1) | 首次部署或更新 Native、Interop 后 | 将两个底层 DLL 复制到 BIMBase 安装目录的 `PLATFORM` 子目录 |
| 2 | [New-BIMBasePlugin.ps1](scripts/New-BIMBasePlugin.ps1) | 新增插件、更改入口路径或更新配置时 | 将同一份 `.plugin` 写入示例目录和软件注册目录，DLL 保持原位 |

### 部署底层 DLL

**预览默认部署**，核对输出的部署目录以及标记为“新增”“更新”或“跳过”的文件。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Deploy-BIMBase.ps1 -WhatIf
```

**执行默认部署**。脚本从 `build\bin\Release` 读取 `BIMBase.Revit.Native.dll` 和 `BIMBase.Revit.Interop.dll`。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Deploy-BIMBase.ps1
```

**指定产物目录和安装目录**。将 `-SourceDir` 设为包含两个 DLL 的目录，将 `-InstallDir` 设为包含 `BIMBase.exe` 的安装根目录。脚本会自动追加 `PLATFORM`。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Deploy-BIMBase.ps1 `
    -SourceDir 'D:\work\BIMBase-RevitCompat\build\bin\Release' `
    -InstallDir 'D:\Program Files (x86)\BIMBase KIT 2027'
```

省略 `-InstallDir` 时，优先读取[工作区终端配置](.vscode/settings.json)中的环境变量 `BIMBASE_INSTALL_DIR`。变量为空时，脚本查找仓库所在盘的 `Program Files (x86)\BIMBase KIT 2027`。更改工作区环境变量后请新建终端。

脚本按 SHA-256 跳过相同文件。更新后应看到“已校验”，被替换的文件会在目标目录保留 `原文件名.时间戳.bak`。部署失败时脚本会尝试恢复本次改动。若提示拒绝访问，请使用对目标目录有写权限的终端。

### 生成并同步插件配置

**预览梁柱斜撑配置**。检查输出的 `EntryAssembly` 和 `PluginId`。预览时也需要入口 DLL 已存在。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\New-BIMBasePlugin.ps1 -PluginName CreateBeamsColumnsBraces -WhatIf
```

**使用同名示例 DLL 生成配置**。下面的命令将 `EntryAssembly` 写为 `build\bin\Release\CreateBeamsColumnsBraces.dll` 的绝对路径。更换插件时，将 `-PluginName` 的值换成 `examples` 下对应的工程目录名。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\New-BIMBasePlugin.ps1 -PluginName CreateBeamsColumnsBraces
```

执行后，以下两处应有内容相同的 UTF-8 配置文件。

- `examples\CreateBeamsColumnsBraces\CreateBeamsColumnsBraces.plugin`
- `C:\ProgramData\PKPM\BIMBase\Plugins\Pro\V1.6\c#plugin\CreateBeamsColumnsBraces.plugin`

**可选的外部 BIMBase 入口**。仅在自行维护额外入口时，才需要以下示例。以后重新生成配置时仍需传入 `-EntryAssembly`，否则入口会恢复为同名示例 DLL。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\New-BIMBasePlugin.ps1 `
    -PluginName CreateBeamsColumnsBraces `
    -EntryAssembly 'D:\BIMBasePlugins\FrameTools\FrameTools.dll'
```

| 参数 | 用法 |
| --- | --- |
| `-PluginName` | 必填。`ApiTestHost` 对应 `tests\ApiTestHost`，其他插件对应 `examples\<插件名>\<插件名>.csproj`，也可写为 `-Name` |
| `-EntryAssembly` | 可选。指定已编译的 .NET Framework 4.8 入口 DLL。省略时使用 `build\bin\Release\<插件名>.dll` |
| `-PluginDir` | 可选。指定软件注册目录，默认使用 `%ProgramData%\PKPM\BIMBase\Plugins\Pro\V1.6\c#plugin`。更改此参数后仍会同步示例目录中的副本 |
| `-PluginId` | 可选。传入已申请的 GUID。省略时优先沿用注册目录中的 ID，其次读取示例目录的副本。两处都没有时生成本地测试 GUID |

脚本优先读取注册目录中的 `Template.plugin`，缺失时从[仓库模板](scripts/Template.plugin)复制。模板的 `LoadStatus` 必须保持为 `false`，生成的配置会设为 `true`。相同内容会跳过，更改前会在原文件旁保留带时间戳的 `.bak`。

## 手动注册外部 BIMBase 插件

关闭 BIMBase，在 `C:\ProgramData\PKPM\BIMBase\Plugins\Pro\V1.6\c#plugin` 手动维护外部工程的 `.plugin` 文件。下例中的名称、开发商、插件 ID 和入口 DLL 绝对路径需替换为实际值。外部工程负责注册命令和功能区按钮，`EntryAssembly` 指向该工程的入口 DLL。确保宿主能解析配套的 Native 和 Interop，再启动 BIMBase。

```xml
<?xml version="1.0" encoding="utf-8"?>
<BIMBasePlugins>
  <Plugin>
    <Name>FrameTools</Name>
    <Description>梁柱支撑</Description>
    <VendorId>Local</VendorId>
    <PluginId>替换为外部插件的实际 ID</PluginId>
    <PluginSDKVersion>1.6.0</PluginSDKVersion>
    <PluginVersion>1.0.0</PluginVersion>
    <EntryAssembly>D:\BIMBasePlugins\FrameTools\FrameTools.dll</EntryAssembly>
    <AssemblyList />
    <SchemaPath />
    <SchemaVersion />
    <ActionChDomainKeys>All</ActionChDomainKeys>
    <LoadStatus>true</LoadStatus>
  </Plugin>
</BIMBasePlugins>
```

## 手工验证

在可编辑的结构测试工程中，准备层底为 0、层高为 3048 mm 的结构楼层，启用撤销。第一次打开命令后取消，确认模型未变化。再次打开后使用默认值生成，预期得到 4 根柱、4 根梁和 8 根斜撑。核对轴线和截面，再执行一次撤销。多层、单点和异常场景见[手工对照用例](docs/CreateBeamsColumnsBraces.md#手工对照用例)。
