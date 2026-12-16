# 在 BIMBase 中快速验证兼容接口

[ApiTestHost](../tests/ApiTestHost/) 是一次注册的 BIMBase 插件，提供命令、管理器和日志。[ApiTests](../tests/ApiTests/) 是可随时重新编译的用例库。日常新增用例只需添加一个 `.cs` 文件。

## 首次安装或更新底层

使用 Windows x64、BIMBase KIT 2027、.NET Framework 4.8 Targeting Pack、支持 C# 12 的 .NET SDK 和 [原生构建工具](../README.md#手动构建)。先保存工程并关闭 BIMBase。在仓库根目录运行以下命令。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Install-ApiTestHost.ps1
```

[安装脚本](../scripts/Install-ApiTestHost.ps1) 会完成以下操作。

1. 配置 CMake，构建 Release x64 的 Native、Interop、ApiTests 和 ApiTestHost。默认从仓库所在盘的 `Kit` 和 `Program Files (x86)\BIMBase KIT 2027` 查找 SDK 与软件。可用 `-SdkRoot` 和 `-InstallDir` 覆盖。
2. [备份并部署](../scripts/Deploy-BIMBase.ps1) 两个底层 DLL 到安装目录的 `PLATFORM`。当前 Interop 需要配套的 ABI v6，宿主需提供 `BPLevelDataModule.dll` 和 `PBCommonAxisManager.dll`。
3. [同步](../scripts/New-BIMBasePlugin.ps1) `tests\ApiTestHost\ApiTestHost.plugin` 到 `%ProgramData%\PKPM\BIMBase\Plugins\Pro\V1.6\c#plugin`。注册入口是 `build\bin\Release\ApiTestHost.dll` 的绝对路径，`ApiTests.dll` 放在它旁边。重复安装沿用插件 ID，内容相同的文件会跳过。

安装目录和注册目录需要写入权限。修改 Native、Interop、ApiTestHost 或移动仓库后，关闭 BIMBase 并重新运行安装脚本。如果使用自定义 `-BuildDir`，两份脚本请指向同一个构建目录。

## 运行第一个用例

1. 启动 BIMBase，打开可编辑的**工程副本**。输入 `BRT`，或点击「Revit API 测试 → 兼容接口 → 测试管理器」。
2. 核对当前工程，选中 [DB.Level.Create](../tests/ApiTests/DB/Level/Create.cs)，点击「运行选中用例」。管理器显示用例输出、耗时、`[PASS]` 或 `[FAIL]`。退出管理器后可在 BIMBase 中检查结果。
3. 用例从 3600 mm 开始，以 3600 mm 为步长避开已有高程，将目标值换算成英尺后调用 `Level.Create`。提交后另开事务，核对新标高、原有高程和结构楼层的层号、边界与层高。
4. **每次成功都保留一个统一标高**，可按日志中的高程核对统一标高数据。不会新增结构楼层或绘制标高符号。独立核对撤销时，在 BIMBase 中撤销本次创建并检查该高程消失。若提示已提交但回读失败、回滚未确认，先核查工程再决定是否重跑。

## 验证轴线与轴网

在已有默认轴网模型的可编辑工程副本中打开 `BRT`，筛选 `DB.Grid`。用例见 [创建和回读](../tests/ApiTests/DB/Grid/Create.cs) 与 [校验和回滚](../tests/ApiTests/DB/Grid/Validation.cs)。

| 用例 ID | 核对内容 | 成功后保留 |
| --- | --- | --- |
| `DB.Grid.Create.Line` | 非零高程斜向直线、端点顺序和中文轴号 | 1 根直线 |
| `DB.Grid.Create.Arc` | 半径 5000 mm 的上半圆，输入非中点，核对弧长中点和弧向 | 1 根圆弧 |
| `DB.Grid.Create.Orthogonal` | 两个方向各 3 根，间距 6000 mm，两端外伸 2000 mm，每组首根改名后自动续号 | 6 根直线 |
| `DB.Grid.Name` | 旧号复用、进位、重复轴号和无效 UTF-16 输入 | 无 |
| `DB.Grid.InvalidInput` | 空参数、非水平曲线、过短直线、共线圆弧和失败后的提交保护 | 无 |
| `DB.Grid.RollBack` | 同批直线和 270° 优弧、回滚与释放后对象失效、轴号释放 | 无 |

三个写入用例都在原事务内检查暂存与提交后的 `Name`、`Curve` 和 `IsCurved`，随后另开事务验证首根轴号已占用，并回滚该检查。可按日志中的轴号和毫米坐标核对图形，手动撤销一次应移除本次新增的全部轴线。**同一用例的基线位置固定，重跑前建议先撤销上一次的结果，避免图形重叠。**

## 验证点式竖直结构柱

在至少有一个结构模型层的可编辑工程副本中筛选 [Creation.ItemFactoryBase.NewFamilyInstance](../tests/ApiTests/Creation/ItemFactoryBase/NewFamilyInstance.cs)。两个用例共用此 ID 前缀。

- `Column` 在最高结构层的 (1000, 2000) 和 (7000, 2000) mm 放置两根 400 × 400 mm 柱。第一根通层，第二根上下各内缩层高的 10%。核对业务键、层号、端点与柱高。**成功后会保留两根柱，可能新增矩形截面。** 重跑前可单步撤销，避免位置重叠。
- `Validation` 检查回滚、跨事务引用、空参数、坐标、类型、结构用途、缺少柱底、偏移后柱高为负及失败后的提交保护。预期不保留构件。

## 日常编写与重跑

在 `tests\ApiTests` 下任意子目录新增 `.cs` 文件。例如 `DB/Line/CreateBound.cs` 可以只检验端点，保持工程不变。

```csharp
using System;
using BIMBase.Structure.DB;

namespace BIMBase.Revit.ApiTests;

public static class LineCases
{
    [ApiTest("DB.Line.CreateBound", "验证有界直线的端点")]
    public static void CreateBound(Action<string> log)
    {
        var a = new Point3(0, 0, 0);
        var b = new Point3(10, 0, 0);
        var line = Line.CreateBound(a, b);
        if (line.GetEndPoint(0) != a || line.GetEndPoint(1) != b)
            throw new InvalidOperationException("线段端点与输入不一致。");
        log("两个端点的坐标和顺序正确。");
    }
}
```

`[ApiTest]` 的第一个参数是稳定且唯一的 ID，忽略大小写。第二个参数是显示标题。方法必须属于公开类型，使用同步 `public static void`，可无参或接收一个 `Action<string>`。正常返回表示通过，校验失败请抛出异常。需要写入时由用例管理事务和单位换算。所有用例在 BIMBase 命令线程运行，请勿把建模操作放到后台任务。

保持 BIMBase 打开，在仓库根目录运行以下命令。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\Build-ApiTests.ps1
```

[编译脚本](../scripts/Build-ApiTests.ps1) 只构建用例项目，先在独立目录编译，再替换 `ApiTests.dll`。编译失败时保留上次成功发布的文件。确认终端显示「已发布」或「未变化」，对照终端与日志中的 12 位 SHA-256 前缀。

| 场景 | 操作 |
| --- | --- |
| 新增、改名或选择用例 | `BRT`，按 ID 或标题筛选。管理器已打开时可点「刷新 DLL」 |
| 改动同一用例的方法体 | 编译通过后输入 `BRR`，按上次运行的 ID 加载当前版本并执行 |
| 本次启动尚未运行，或工程路径变化 | `BRR` 打开管理器，由用户选择用例 |
| 缺少 DLL、文件损坏、ID 重复或方法签名错误 | 宿主停止本次操作，修复后重新发布并刷新 |
| 上次的 ID 已删除 | `BRR` 报错，用 `BRT` 重新选择 |

每次加载都按文件内容判断版本。宿主从字节加载用例，文件可替换。相同内容会复用已发现的用例，所以请避免用静态字段保存工程对象。[.NET Framework 无法单独卸载程序集](https://learn.microsoft.com/zh-cn/dotnet/standard/assembly/load-unload)，长时间频繁改版后可重启 BIMBase 释放旧版本。仅用此机制加载可信的本地代码。

## 查看日志

日志按天追加到 `%LOCALAPPDATA%\BIMBase-RevitCompat\ApiTests\yyyy-MM-dd.log`。执行记录包含工程路径、用例 ID、版本、业务输出和耗时。异常记录包含调用栈。使用 PowerShell 查看当天最后 60 行。

```powershell
Get-Content -LiteralPath "$env:LOCALAPPDATA\BIMBase-RevitCompat\ApiTests\$(Get-Date -Format yyyy-MM-dd).log" -Encoding UTF8 -Tail 60
```
