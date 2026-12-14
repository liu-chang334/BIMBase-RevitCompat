# BIMBase Revit 兼容层

首个迁移目标为 Revit 2027.3 SDK 的 [CreateBeamsColumnsBraces C# 命令](docs/CreateBeamsColumnsBraces.md)。本次实现 [研发工作流](01研发工作流.md) 中的第二层和第三层，面向 Windows x64、BIMBase KIT 2027（ChangeSet_75971）和 .NET 10。**尚未编译或在宿主中运行。**

| 层 | 入口 | 职责 |
| --- | --- | --- |
| C# 互操作层 | [StructuralTransaction.cs](managed/BIMBase.Revit.Interop/StructuralTransaction.cs) · [NativeMethods.cs](managed/BIMBase.Revit.Interop/NativeMethods.cs) | 管理一次命令会话，复制楼层和族类型信息，使用 `LibraryImport` 调用原生 DLL |
| C++ 封装层 | [C ABI](native/include/bimbase_revit.h) · [导出及错误处理](native/src/Bridge.cpp) · [Kit 建模](native/src/Structure.cpp) | 持有工程句柄，将标准截面映射为类型，在一个可撤销事务组中创建柱、直梁和直线斜撑 |

当前产物供宿主进程内调用。加载原始 `.addin` 和插件 DLL 还需要命令加载器，以及第一层 `RevitAPI` 和 `RevitAPIUI` 兼容程序集。

## 手动构建

需要 CMake 3.24 或更高版本、Visual Studio 的 MSVC x64 工具集和对应 MFC 组件、.NET 10 SDK，以及包含头文件和 x64 Release 导入库的 BIMBase Kit。生成器需与已安装的 Visual Studio 版本匹配。本机使用 Visual Studio 2026 时可在仓库根目录执行以下 PowerShell 命令。

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DBIMBASE_SDK_ROOT=D:/Kit
cmake --build build --config Release
```

Visual Studio 2022 对应的生成器为 `Visual Studio 17 2022`。若终端已从 [工作区设置](.vscode/settings.json) 取得 `BIMBASE_SDK_ROOT`，可省略命令中的 SDK 路径。使用 Ninja 时请在 x64 开发者终端配置，去掉 `-A x64` 并指定 `-DCMAKE_BUILD_TYPE=Release`。

- 默认生成 `build/bin/Release/BIMBase.Revit.Native.dll` 和 `build/bin/Release/BIMBase.Revit.Interop.dll`。托管中间文件位于 `build/dotnet`。
- 只构建 C++ 时，配置阶段追加 `-DBUILD_INTEROP=OFF`。重新构建两层时显式改回 `ON`。
- CMake 在指定 Kit 下查找各模块导入库，托管目标通过 `dotnet build` 构建。两层均不引用 Autodesk DLL，也不修改 SDK 样例或向宿主安装文件。

## 在宿主中手动调用

1. 在 BIMBase 打开可编辑的测试工程，选择结构专业，准备一个层底为 0、层高为 3048 mm 的结构楼层，以及可用的标准截面。启用撤销，避免命令运行时存在其他事务组。
2. 在已有的 .NET 10 x64 宿主回调项目中引用托管 DLL，加入 [示例源码](examples/CreateBeamsColumnsBraces.cs)。让两份 DLL 位于同一可解析目录，并确保宿主已加载匹配版本的 Kit 模块。此示例不参与默认构建。
3. 在 BIMBase 主线程的命令回调中调用 `BIMBase.Revit.Examples.CreateBeamsColumnsBraces.CreateDefaultFrame()`。**此调用会向当前工程新增构件**，采用前两个标高和每类首个可用截面。重复调用会追加一批构件。
4. 预期返回 16 个业务键，依次为 8 根斜撑、4 根梁和 4 根柱。核对位置、截面和楼层，执行一次撤销。其他场景见 [手工对照用例](docs/CreateBeamsColumnsBraces.md#手工对照用例)。

通过此示例可以单独检查互操作和建模链路。原插件的窗体、绑定、命令返回值需要在第一层及加载器接入后另行对照。
