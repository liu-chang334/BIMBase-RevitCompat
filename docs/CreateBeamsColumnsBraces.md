# CreateBeamsColumnsBraces 迁移分析

首个目标为 Revit 2027.3 SDK 的 **C# 命令**。以下内容来自源码及现有程序集的只读元数据。数量和坐标按算法推算，待手工对照，尚未编译或运行。

## 样例基线

| 项目 | 取值 |
| --- | --- |
| 样例目录 | `REVIT_SDK_SAMPLES_DIR/CreateBeamsColumnsBraces/CS`，路径变量见 [工作区配置](../.vscode/settings.json) |
| 项目 | `CreateBeamsColumnsBraces.csproj` 导入 `VSProps/SDKSamples.props` 和 `SDKSamples.targets`，目标为 `net10.0-windows`、x64、WinForms |
| 清单 | `CreateBeamsColumnsBraces.addin`，Command，`UseRevitContext=False`，相对程序集名 `CreateBeamsColumnsBraces.dll` |
| 入口 | `Revit.SDK.Samples.CreateBeamsColumnsBraces.CS.Command`，ClientId 为 `74e3d44b-5ad6-4c58-a3f1-3107c4108fc4` |
| 现有 DLL | `bin/Debug/net10.0-windows/CreateBeamsColumnsBraces.dll`，AMD64，版本 `1.0.9838.29463` |
| SHA-256 | `92DF1D78E63C6018F97AC3CD39DD16C4E21C9A8EBF9EB20C2B4A9FF4E6E6A50F` |
| 直接依赖 | `RevitAPI`、`RevitAPIUI` 均为 `27.0.4.0`、`Culture=neutral`、`PublicKeyToken=null`。其余均为 .NET 10 系统程序集 |

## 命令流程与第一层接口

以下行号取自 `CreateBeamsColumnsBraces.cs`。类型和成员的归属按样例 DLL 的引用记录列出。后续兼容程序集需要保留声明类型、继承关系、参数及返回类型，尤其是两个创建重载。

| 阶段 | 原插件调用及行为 |
| --- | --- |
| 进入命令，45–48、108 行 | 读取 `Transaction(Manual)`、`Regeneration(Manual)` 和 `Journaling(NoCommandData)` 特性。实现 `UI.IExternalCommand.Execute(ExternalCommandData, ref string, DB.ElementSet) → UI.Result`，沿 `ExternalCommandData.Application → UIApplication.ActiveUIDocument → UIDocument.Document` 取得文档。 |
| 事务，108 行 | `new DB.Transaction(document, "CreateBeamsColumnsBraces")`。在初始化和显示窗体前调用 `Start()`，初始化失败、取消或异常调用 `RollBack()`，确定后调用 `Commit()`，三个方法均返回 `TransactionStatus`。提示用 `UI.TaskDialog.Show(string, string) → TaskDialogResult`。 |
| 枚举，253 行 | 两次 `new FilteredElementCollector(document).OfClass(Type).GetElementIterator()`，分别取 `Level` 和 `Family`。迭代器提供 `Reset()`、`MoveNext() → bool`、`Current → Element`，遍历族前不调用 Reset。按 `Level.Elevation` 升序排列，完全相同的标高会使 `SortedList.Add` 抛出异常，导致初始化失败。 |
| 选型，253、466 行 | `Family.GetFamilySymbolIds() → ISet<ElementId>`，`DB.Document.GetElement(ElementId) → Element`，结果需能转换为 `FamilySymbol`。按 `Element.Category.Name` 精确匹配英文字符串。梁和斜撑共享 `Structural Framing` 候选，柱用 `Structural Columns`。显示名由 `FamilySymbol.Family` 及族和类型的 `Element.Name` 组成。 |
| 布置，153、236 行 | `UV(double, double)`、`U`、`V` 生成网格。逐层先布置所有斜撑，再布置所有梁，最后布置柱。创建前检查 `FamilySymbol.IsActive`，必要时调用 `Activate()`。 |
| 柱，323 行 | `DB.Document.Create` 返回 `Autodesk.Revit.Creation.Document`。点重载声明在其基类 `Creation.ItemFactoryBase` 上，签名为 `NewFamilyInstance(XYZ, FamilySymbol, Level, StructuralType) → FamilyInstance`。传入 `XYZ(x, y, 0)` 和顶标高，再设置底标高、顶标高、顶偏移、底偏移。 |
| 梁和斜撑，376、399 行 | 用 `XYZ(double, double, double)`、`Line.CreateBound(XYZ, XYZ) → Line` 构造轴线。线重载声明在 `Creation.Document` 上，签名为 `NewFamilyInstance(Curve, FamilySymbol, Level, StructuralType) → FamilyInstance`。梁传顶标高。每根斜撑先传底标高，再将参考标高设为顶标高。 |

样例调用 `Element.get_Parameter(BuiltInParameter) → Parameter`。本机 `REVIT_API_DIR` 下的 27.0.4.0 程序集将 `BuiltInParameter` 定义为 **Int64**，`DB.Structure.StructuralType` 为 **Int32**，其中 `Beam=1`、`Brace=2`、`Column=3`。

| 参数 | 枚举值 | 写入方式，均返回 bool |
| --- | ---: | --- |
| `FAMILY_BASE_LEVEL_PARAM` | -1001350 | `Parameter.Set(baseLevel.Id)`，参数类型为 `ElementId` |
| `FAMILY_TOP_LEVEL_PARAM` | -1001351 | `Parameter.Set(topLevel.Id)` |
| `FAMILY_TOP_LEVEL_OFFSET_PARAM` | -1001358 | `Parameter.Set(0.0)`，参数类型为 `double` |
| `FAMILY_BASE_LEVEL_OFFSET_PARAM` | -1001357 | `Parameter.Set(0.0)` |
| `INSTANCE_REFERENCE_LEVEL_PARAM` | -1001383 | `Parameter.Set(topLevel.Id)` |

**失败路径要独立检查。** `AddInstance` 会捕获建模异常并返回 `false`。`CreateBeamsColumnsBracesForm.cs` 第 105 行的 `OKButton_Click` 忽略这个返回值，仍会关闭窗体并返回 OK。插件也不检查 `Parameter.Set` 和 `Commit` 的返回值。兼容层应保留写入失败原因并阻止部分提交。验收需对照模型结果和事务状态，单看 `Result.Succeeded` 可能误判。

## 两层如何接入

[手动构建与调用说明](../README.md) · [完整单层示例](../examples/CreateBeamsColumnsBraces.cs) · [C ABI](../native/include/bimbase_revit.h) · [C# 接口](../managed/BIMBase.Revit.Interop/StructuralTransaction.cs)

| 上层需要的操作 | 本次实现 | 映射与限制 |
| --- | --- | --- |
| `Transaction.Start`、活动文档 | `StructuralTransaction.Start(name)` → `br_begin` | 取得活动工程的 `BPProjectHandle` 和目录快照。一个命令独占一个会话，须在 BIMBase 主线程调用和释放。 |
| 枚举 `Level` | `Levels` → `br_level` | 结构专业当前楼层表，全楼视图改用组装后的结构楼层表。仅取非夹层的模型楼层。N 个连续楼层按层底升序排列，补最后一层的层顶作为第 N+1 个标高。楼层不连续时拒绝建模。 |
| 枚举 `Family` 和 `FamilySymbol` | `Symbols` → `br_symbol` | 按 `PBM_CommonData` 下的 `PBStandardSectionProfile` 业务键去重，筛选有正宽高的截面。每个截面生成柱和结构框架两个类型 ID，梁和斜撑都使用框架类型。按类别和截面类型名分配族 ID。第一层可按 `FamilyId` 分组，按 `Id` 建立类型索引。 |
| 类型名称与激活 | `SymbolInfo` | 类别返回原插件要求的英文名。族名来自截面类型，类型名使用截面描述和数据 ID。已有截面视为 `IsActive=true`，第一层可将其 `Activate()` 处理为空操作。空目录不自动补截面。 |
| 点创建柱 | `NewColumn` → `br_new_column` | 接受样例的零 Z 布置点和顶标高，暂存 XY。用最终底、顶标高分别加偏移计算两端坐标及 `PBStructColumn` 的高度。 |
| 线创建梁或斜撑 | `NewFraming` → `br_new_framing` | 直梁由顶标高定位到下方的物理层。斜撑以底标高选物理层，其参考标高需设为相邻顶标高。线端点使用绝对坐标，不随参考标高二次平移。 |
| 五个 `Parameter.Set` | `SetLevel`、`SetOffset` → `br_set_level`、`br_set_offset` | 支持上表中的参数和类型组合。柱和斜撑需跨相邻标高。设置成功后第一层可返回 `true`。当前参数用于生成轴线及楼层归属，未建立随标高变化自动更新的 Revit 参数约束。 |
| 提交、获取 ID | `Commit`、`GetInstanceKey` → `br_commit`、`br_instance_key` | 提交前复查活动工程、楼层及选中截面。按原顺序创建 `PBStructBrace`、`PBStructBeam`、`PBStructColumn`，材料随楼层。用 `addToPBProject` 写入，回读轴线与截面。提交后可查 `BPDataKey` 的 `ClassId` 和 `DataId`。 |
| 取消与释放 | `RollBack`、`Dispose` → `br_rollback`、`br_close` | 提交前只存在暂存数据，取消时直接丢弃。无论成功或异常，都应通过 `using` 或 `finally` 释放会话。 |

### 调用约定与失败处理

- 接口侧为英尺，Kit 侧为毫米。坐标使用工程坐标系，不叠加楼层表的基准偏移。楼层连续性和端点回读容差为 0.01 mm。首版只映射工程已有的标准截面，不读取 RFA 或求解族参数。
- 会话为 64 位不透明值，元素 ID 为有符号 64 位会话内标识。所有结构按 8 字节对齐上限布局。事务名传入 UTF-8，返回的 UTF-16 名称由原生层持有至关闭会话，托管侧立即复制。关闭后不得复用 ID。查询已提交实例时再按原工程、业务键及 GUID 查找，删除或撤销后查不到即报错。
- 写调用失败会阻止继续提交。提交时才开启 Kit 事务组，写入或结束事务失败时调用 `cancelToPos` 恢复到组前位置。若回滚无法确认，`InteropException.RollbackUnconfirmed` 为真，需检查工程后再继续。原生错误用 `br_last_error` 取同线程的 UTF-8 诊断。
- 第一层接入时应让提交失败抛出异常，并保留原始诊断。对于在调用互操作层之前就失败的操作（例如第一层构造无效曲线），第一层也需要记录失败并拒绝提交，防止样例吞掉异常。未产生写调用的空事务不会创建 Kit 撤销记录。

## 手工对照用例

准备一组连续楼层，柱与框架各至少一个可用类型。为区分梁和斜撑的选型，可为两者选不同截面。以下坐标均为轴线坐标，按 `1 ft = 304.8 mm` 换算。每次从相同初始模型开始，按新增业务构件计数。

| 场景 | 输入 | 预期检查项 |
| --- | --- | --- |
| 默认单层 | 标高 0、10 ft，X=2、Y=2，间距 20 ft，1 层 | 4 柱、4 梁、8 斜撑，共 16 件。柱脚和柱顶分别位于 0 和 3048 mm，梁两端位于 3048 mm。 |
| 非零起点、多层、含内部跨 | 标高 -10、0、12 ft，X=3、Y=2，间距 20 ft，2 层 | 12 柱、14 梁、28 斜撑，共 54 件。第二层柱从 0 到 12 ft。首层斜撑从 -5 ft 到 0，第二层从 6 ft 到 12 ft。检查中间轴线上的梁和斜撑。 |
| 单个网格点 | 标高 10、20 ft，X=1、Y=1，1 层 | 仅 1 根柱，柱底为 10 ft，柱顶为 20 ft。可发现把输入点 Z 当作柱底的错误。 |
| 标高不足 | 仅 2 个标高，选 2 层 | 提示增加标高，无新增构件。原窗体仍可能返回 OK。 |
| 取消或缺类型 | 取消对话框，或缺少柱或框架类型 | 取消并回滚，无新增构件。缺类型时窗体先提示。 |
| 写入失败与撤销 | 模拟中途失效的截面，另在成功建模后执行一次撤销 | 失败时应能追溯原因，无部分构件残留。成功时一次撤销应移除整个批次，原有构件保持不变。 |

默认算例中，沿 X 轴的第一跨有两根斜撑，起点分别为 `(0, 0, 1524)`、`(6096, 0, 1524)` mm，共同终点为 `(3048, 0, 3048)` mm。检查更改参考标高后轴线有无额外平移。沿 Y 轴的第一跨交换 X、Y 坐标即可。

一般情况下，X、Y 是柱点数，各为 1–20，间距范围为 `(5, 30000]` ft。层数 F 为 1–10，至少需要 F+1 个不同标高。每层共 `B = (X-1)·Y + X·(Y-1)` 跨，整批应有 `F·X·Y` 根柱、`F·B` 根梁和 `2·F·B` 根斜撑。
