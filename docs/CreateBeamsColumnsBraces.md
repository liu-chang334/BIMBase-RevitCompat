# CreateBeamsColumnsBraces 源码迁移

以 `REVIT_SDK_SAMPLES_DIR/CreateBeamsColumnsBraces/CS` 中的 `CreateBeamsColumnsBraces.cs` 和 `CreateBeamsColumnsBracesForm.cs` 为行为基线。BIMBase 端通过 `BIMBase.Revit.Interop.dll` 中的 `BIMBase.Structure` 接口，复现按柱网批量生成多层框架的功能。以下数量和坐标由源码推算，待手工对照。

## BIMBase 命令入口

功能区、窗体、重建标记和支撑操作参考 `BimBaseCppMcp/plugins/create_beams_columns_braces/cs` 及其配套的 C++ 实现。构建只使用本仓库的源文件和本机 KIT。[插件配置](../examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cmake)将以下模块编入同一个 `CreateBeamsColumnsBraces.dll`。

| 目录 | 作用 |
| --- | --- |
| [Host](../examples/CreateBeamsColumnsBraces/Host/) | net48 下注册「快速框架模型 · BIMBase」功能区和三个主线程命令，响应菜单切换，关闭时解除订阅 |
| [UI](../examples/CreateBeamsColumnsBraces/UI/) | 框架预览、材料和截面选择、支撑操作范围确认。界面输入使用毫米 |
| [Model](../examples/CreateBeamsColumnsBraces/Model/) | 校验连续楼层与梁高，计算柱网、梁跨、斜撑轴线。绘制预览和写入共用同一份 `FramePlan` |
| [Resources](../examples/CreateBeamsColumnsBraces/Resources/) | 嵌入程序集的三个按钮图标 |

按 [README](../README.md#接入梁柱支撑示例) 注册生成的 DLL。也可在自己的 BIMBase 主线程命令中调用 [CreateBeamsColumnsBraces](../examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cs) 的公开方法。下表中的 `owner` 为可选的 `IWin32Window`。

| 调用方式 | 行为 |
| --- | --- |
| `Run(owner)` | 功能区直接调用 `CBCB`。命令栏也可使用单独注册的 `BRCreateBeamsColumnsBraces`，两者均生成带半层斜撑的框架。 |
| `RunWithoutBraces(owner)` | `BRCreateBeamsColumns`。生成梁柱，不生成支撑。 |
| `ManageBraces(owner)` | `BRManageFrameBraces`。预览并确认批量支撑操作。 |
| `CreateFrame(configure)` | 供外部工程自定义参数或交互。回调接收当前工程的 `FrameOptions`，同步返回 `true` 提交，返回 `false` 取消。返回业务键数组，取消时为空，失败抛出异常。 |
| `CreateDefaultFrame()` | 优先使用工程中第一个可用截面，缺少截面时使用默认矩形。直接写入并返回业务键，不弹出窗体。 |

两个生成窗体默认柱截面为 400 × 400 mm、梁为 300 × 500 mm、支撑为 200 × 200 mm。默认材料随楼层，三类构件均可独立改选混凝土 C30、C40、C50 或钢材 Q235、Q355。

`CreateFrame` 和 `CreateDefaultFrame` 直接追加构件，保留无界面调用方式，跳过重建和标记。例如下面的调用会按 3 × 2 柱网写入两层框架。

```csharp
using BIMBase.Structure.DB.Structure;

var keys = BIMBase.Revit.Examples.CreateBeamsColumnsBraces.CreateFrame(options =>
{
    options.SpacingFeet = 20;
    options.XCount = 3;
    options.YCount = 2;
    options.Floors = 2;
    options.Column = options.ColumnTypes[0];
    options.Beam = options.FramingTypes[0];
    options.BeamMaterial = StructuralMaterial.C30;
    options.BraceMaterial = StructuralMaterial.Q355;
    return true;
});
```

## 与 Revit 示例的功能对照

| 原示例 | BIMBase 重写 |
| --- | --- |
| `Command.Execute`、`Transaction` | `CreateFrame` 启动一次 `DB.Transaction`，同一会话内读取目录、配置参数、提交及回读业务键。 |
| `Initialize` 枚举标高及族类型 | 使用 `Levels` 和 `FamilySymbols`，按结构类别筛选。窗体显示截面类型名和描述，选择对应当前会话内的 ID。 |
| `TextBoxRefresh` 与窗体校验 | 默认柱距 6096 mm（20 英尺），X、Y 各 2 个柱点，1 层。柱距范围为 (5, 30000] 英尺，X、Y 各为 1 至 20 的整数，层数上限取 10 和从最低层起的连续可用楼层数中的较小值。 |
| `CreateMatrix` | 工程原点为起点，第 i、j 个柱点为 `(i × 柱距, j × 柱距, 0)`，从 0 开始计数。柱点数与跨数相差 1。 |
| `AddInstance` | 自最低标高向上逐层生成。在同一层先创建全部斜撑，再创建梁，最后放柱。沿 Y 逐行遍历，每个点依次连接 +X 和 +Y 的相邻点。 |
| `PlaceBrace` | 每跨两根斜撑，起点在两端柱的半层高处，终点为梁的跨中。以底标高创建，参考标高设为层顶。 |
| `PlaceBeam` | 每跨一根直梁，轴线两端的 Z 均为层顶绝对标高。 |
| `PlaceColumn` | 每个柱点在本层生成一根柱，传入层顶作为初始标高，设置底、顶标高和两个零偏移。 |

### 类别与参数

`StructuralCategory.Columns` 对应原示例的 `OST_StructuralColumns`，`StructuralCategory.Framing` 对应 `OST_StructuralFraming`。直接使用枚举筛选，避免依赖界面语言。梁和斜撑可分别选取不同框架截面。BIMBase 使用工程中的标准截面，不导入 RFA 文件。

| Revit 参数 | 原编号 | 本库 StructuralParameter | 调用及取值 |
| --- | ---: | --- | --- |
| `FAMILY_BASE_LEVEL_PARAM` | -1001350 | `BaseLevel` | 柱，`SetLevel` 传底标高 ID |
| `FAMILY_TOP_LEVEL_PARAM` | -1001351 | `TopLevel` | 柱，`SetLevel` 传顶标高 ID |
| `FAMILY_TOP_LEVEL_OFFSET_PARAM` | -1001358 | `TopOffset` | 柱，`SetOffset` 传 0 英尺 |
| `FAMILY_BASE_LEVEL_OFFSET_PARAM` | -1001357 | `BaseOffset` | 柱，`SetOffset` 传 0 英尺 |
| `INSTANCE_REFERENCE_LEVEL_PARAM` | -1001383 | `ReferenceLevel` | 斜撑，`SetLevel` 传顶标高 ID |

**与原示例的交互差异**包括中文界面、实时数量预览和提交前校验。原示例可能忽略 `AddInstance` 的失败返回值。重写后参数不合法时禁用“生成”，建模异常中止后续写入，提交前核对暂存数量。提交后若业务键读取失败，提示先检查已写入的模型，避免重复生成。

## Interop 与 Native 接口

[手动构建与调用说明](../README.md) · [多层建模示例](../examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cs) · [C ABI](../native/include/bimbase_revit.h) · [事务](../managed/BIMBase.Revit.Interop/DB/Transaction.cs) · [工程文档](../managed/BIMBase.Revit.Interop/DB/Document.cs) · [创建接口](../managed/BIMBase.Revit.Interop/Creation/Document.cs)

### C# 成员

示例通过 `Transaction.Start(name)` 打开一次事务，用 `var doc = tx.Document` 取得当前工程。`doc` 是 `BIMBase.Structure.DB.Document`，`doc.Create` 是 `BIMBase.Structure.Creation.Document`。两者共用 `tx` 的会话。通常只需引入 `BIMBase.Structure.DB` 和 `BIMBase.Structure.DB.Structure`，需要捕获 `InteropException` 时再引入 `BIMBase.Structure.Exceptions`。

**旧插件迁移**　原 `StructuralTransaction.Start` 改为 `Transaction.Start`。提交、回滚和释放仍由 `tx` 处理，目录、参数和批处理移到 `doc`，创建方法移到 `doc.Create`。旧版 `SymbolInfo`、`tx.Symbols`、`tx.RectangularSymbol(...)` 分别对应 `FamilySymbol`、`doc.FamilySymbols`、`doc.Create.RectangularFamilySymbol(...)`。`NewColumn` 和 `NewFraming` 的类型 ID 命名实参为 `familySymbolId`。插件需更新引用代码并重新编译。本次拆分沿用 C ABI v3。

| C# 调用 | Native 入口 | 返回值 |
| --- | --- | --- |
| `Transaction.Start(string name)` | `br_begin` | `Transaction`，由调用方负责释放 |
| `doc.Levels` | `br_level` | `IReadOnlyList<LevelInfo>`，启动时复制 |
| `doc.FamilySymbols` | `br_symbol` | `IReadOnlyList<FamilySymbol>`，启动时复制 |
| `doc.Storeys` | `br_level` | 真实楼层的 `Number`、`Base`、`Top` 和 `Height` |
| `doc.Create.RectangularFamilySymbol(category, widthMm, heightMm)` | `br_rectangular_symbol` | `FamilySymbol`，整数毫米规格，延迟至提交时创建 |
| `doc.SetMaterial(instance, material)` | `br_set_material` | 设置暂存构件的 `StructuralMaterial` |
| `doc.GetGeneratedFrameCount()` | `br_frame_count` | 快照中带有有效框架标记的构件数 |
| `doc.PrepareFrameReplacement(confirmedCount)` | `br_prepare_frame` | 在暂存首根构件前选择重建，首次生成传查询所得的 0 |
| `doc.PreviewBraces(options)` | `br_preview_braces` | `BracePreview`，包含影响数量 `Count` 和操作后数量 `Remaining` |
| `doc.StageBraces(preview)` | `br_stage_braces` | 暂存当前会话最后一次有效预览，随后调用 `Commit()` |
| `doc.Create.NewColumn(Point3 point, long familySymbolId, long level)` | `br_new_column` | `long` 临时实例 ID |
| `doc.Create.NewFamilyInstance(Point3 location, FamilySymbol symbol, Level level, StructuralType structuralType)` | `br_new_family_instance_at_point` | [竖直柱](../references/04Revit与BIMBase结构建模对比及封装设计记录.md#231-点式竖直结构柱)的 `FamilyInstance` 快照，传层底时自动约束到层顶 |
| `doc.Create.NewFamilyInstance(Curve curve, FamilySymbol symbol, Level level, StructuralType structuralType)` | `br_new_family_instance` | `FamilyInstance` 实例快照，`Id` 为临时实例 ID |
| `doc.Create.NewFraming(Point3 start, Point3 end, long familySymbolId, long level, StructuralKind kind)` | `br_new_framing` | `long` 临时实例 ID |
| `doc.SetLevel(long instance, StructuralParameter parameter, long level)` | `br_set_level` | `void`，最后一个参数是标高 ID |
| `doc.SetOffset(long instance, StructuralParameter parameter, double feet)` | `br_set_offset` | `void`，偏移单位为英尺 |
| `tx.Commit()` | `br_commit` | `void`，成功后可查询业务键 |
| `doc.GetInstanceKey(long instance)` | `br_instance_key` | `BusinessKey`，限提交成功后至释放前 |
| `tx.RollBack()` | `br_rollback` | `void`，仅适用于未提交的事务 |
| `tx.Dispose()` | `br_close` | `void`，释放会话及未提交的数据 |
| `InteropException.Status`、`Message` | 失败状态码、`br_last_error` | `int`、`string`，Interop 已复制错误信息 |

`Point3` 的 `X/Y/Z` 和 `LevelInfo.Elevation` 为 `double`。`LevelInfo.Id`、`FamilySymbol.Id`、`FamilySymbol.FamilyId` 均为 `long`。`FamilySymbol.Section` 以及提交后查询的 `BusinessKey` 都包含 `long ClassId` 和 `long DataId`，前者标识截面，后者标识已生成的构件。`NewFamilyInstance` 接收 `FamilySymbol` 对象，`NewColumn` 和 `NewFraming` 接收 `FamilySymbol.Id`，不要传 `FamilyId` 或截面业务键。

### 按曲线创建族实例

以下示例要求工程至少有一个结构楼层，层高大于 500 mm。坐标使用英尺。可直接传入 `doc.Levels[i]`、`storey.Base` 或 `storey.Top`，这些 `LevelInfo` 快照可隐式转换为 `Level`。

```csharp
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

using var tx = Transaction.Start("创建圆弧梁");
var doc = tx.Document;
Level level = doc.Storeys[0].Top;
FamilySymbol symbol = doc.Create.RectangularFamilySymbol(StructuralCategory.Framing, 300, 500);
double z = level.Elevation;
Curve axis = Arc.Create(new Point3(0, 0, z), new Point3(20, 0, z), new Point3(10, 5, z));
FamilyInstance beam = doc.Create.NewFamilyInstance(axis, symbol, level, StructuralType.Beam);
tx.Commit();
BusinessKey key = doc.GetInstanceKey(beam.Id);
```

- 直梁和支撑使用 `Line.CreateBound(start, end)`。水平圆弧梁可用 `Arc.Create(end0, end1, pointOnArc)`，第三点决定弧段，允许取非半程点。也可按 SDK 的 CurvedBeam 示例传圆心、半径、起止角和两个正交单位向量。整圆、椭圆、样条和弧形支撑不在支持范围内。
- 梁优先归入参考标高下方与它相接的楼层。若标高只作为层底，则使用该层。支撑可按 CreateBeamsColumnsBraces 示例传层底，也可按 FrameBuilder 示例传层顶。标高为两层共用时，支撑两端均不高于标高且至少一端在其下方时归入下层，其余归入上层。定位点保留绝对高程。
- `FamilyInstance` 保存创建时的 `Symbol`、`Level`、`Curve` 和 `StructuralType`。后续设置支撑的 `ReferenceLevel` 不改变此快照。参数无效或写入失败时抛异常并阻止本次事务提交。示例中的族类型取自 BIMBase 截面目录或本事务声明的临时规格，均可直接使用。

### 重建和批量管理支撑

- 窗体生成的构件写入 `CreateBeamsColumnsBraces.Frame` 属性，值为构件自身 GUID。两种生成模式及参考工程共用此标记。重建会替换项目中所有标记有效的框架构件。旧版未标记构件、手工构件和单独补齐的支撑不参与替换。
- 支撑管理单独使用一次事务。批量修改及删除覆盖全工程的独立支撑，包括手工创建的支撑。桁架支撑不作为修改或删除目标。修改可单独更换截面、材料或同时更换。编辑时 `Material = null` 保持原值，`FollowStorey` 恢复随层材料。
- 补齐按各楼层的直梁和柱端匹配，从柱底连至对侧梁端，可选 X 形交叉撑。跳过已有半层撑的跨、重复方向和柱端不唯一的跨。起终点 Z 偏移分别叠加到两端。单批最多补齐 10000 根。
- “只保留外围支撑”仅移除两侧都有矩形闭合跨的内部支撑。平面匹配容差为 1 mm。无法匹配楼层、弧形或无法明确判定为内部的支撑会保留。
- 预览不写入模型。重新预览后旧结果失效，空预览不能暂存。提交时复查楼层、构件键、GUID、轴线、标记和独立支撑归属。模型发生相关变化时需重新打开命令。该检查不比较所有材料和截面属性。

```csharp
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

using var tx = Transaction.Start("补齐交叉撑");
var doc = tx.Document;
var preview = doc.PreviewBraces(new BraceOptions(BraceAction.Add, Cross: true));
// Confirm 由调用方实现，展示预计数量并征求确认。
if (preview.Count > 0 && Confirm(preview.Count))
{
    doc.StageBraces(preview);
    tx.Commit();
}
```

### 建模语义

| 上层需要的操作 | 本次实现 | 映射与限制 |
| --- | --- | --- |
| `Transaction.Start`、活动文档 | `Transaction.Start(name)` → `br_begin` | 取得活动工程的 `BPProjectHandle` 和目录快照。一个命令独占一个会话，须在 BIMBase 主线程调用和释放。 |
| 枚举 `Level` | `doc.Levels` → `br_level` | v4 起含工程统一标高和结构楼层边界。窗体使用 `doc.Storeys` 中从最低层起的连续模型楼层，排除夹层。全楼视图使用组装后的结构楼层表。楼层间有间隙时单独保留前一层的层顶。 |
| 枚举 `Family` 和 `FamilySymbol` | `doc.FamilySymbols` → `br_symbol` | 按 `PBM_CommonData` 下的 `PBStandardSectionProfile` 业务键去重，筛选有正宽高的截面。每个截面生成柱和结构框架两个类型 ID，梁和斜撑都使用框架类型。按类别和截面类型名分配族 ID。示例直接使用选中类型的 `Id`。 |
| 类型名称与激活 | `FamilySymbol` | `Category` 保存原生枚举，`CategoryName` 用于显示。族名来自截面类型，类型名使用截面描述和数据 ID。已有截面视为 `IsActive=true`，Interop 无需激活操作。矩形规格由 `doc.Create.RectangularFamilySymbol` 显式声明，`IsPending` 为真，`Section` 为零键。仅提交真正使用的规格时才在工程内获取或创建截面。 |
| 点创建柱 | `doc.Create.NewColumn` → `br_new_column` | 接受样例的零 Z 布置点和顶标高，暂存 XY。用最终底、顶标高分别加偏移计算两端坐标及 `PBStructColumn` 的高度。 |
| 曲线创建梁或斜撑 | `doc.Create.NewFamilyInstance` → `br_new_family_instance` | 为梁和支撑确定所属楼层，可直接提交。圆弧梁由 KIT 三点拟圆，按弧中点写入，回读基线时核对弧形。 |
| 原端点接口 | `doc.Create.NewFraming` → `br_new_framing` | 直梁传层顶标高。斜撑传层底标高，需另设相邻层顶为参考标高。 |
| 五个 `Parameter.Set` | `doc.SetLevel`、`doc.SetOffset` → `br_set_level`、`br_set_offset` | 支持上表中的参数和类型组合。柱和斜撑需跨相邻标高。Interop 两个方法正常返回 `void`，失败则抛出异常。当前参数用于生成轴线及楼层归属，未建立随标高变化自动更新的 Revit 参数约束。 |
| 提交、获取 ID | `tx.Commit`、`doc.GetInstanceKey` → `br_commit`、`br_instance_key` | 提交前复查活动工程、楼层及选中截面。按原顺序创建 `PBStructBrace`、`PBStructBeam`、`PBStructColumn`，默认材料随楼层。用 `addToPBProject` 写入，回读轴线与截面。提交后可查 `BPDataKey` 的 `ClassId` 和 `DataId`。 |
| 取消与释放 | `tx.RollBack`、`tx.Dispose` → `br_rollback`、`br_close` | 提交前只存在暂存数据，取消时直接丢弃。无论成功或异常，都应通过 `using` 或 `finally` 释放会话。 |

### 调用约定与失败处理

- 当前 Interop 调用 `br_begin` 时请求 x64 C ABI v6，旧版 Native 会在打开会话时拒绝。新版 Native 保留 v2～v5 的入口、布局和各自的标高目录语义。`BR_Point` 大小为 24 字节，分量偏移依次为 0、8 和 16。`BR_Curve` 大小为 80 字节，类型、起点、终点和弧上点的偏移依次为 0、8、32 和 56。
- 目录下标从 0 开始。`BR_Point`、`BR_Level`、`BR_Key`、`BR_FamilySymbol`、`BR_BraceOptions`、`BR_BracePreview` 大小依次为 24、32、16、72、40、16 字节。`BR_Level` 层高偏移为 16，层号偏移为 24。`BR_FamilySymbol` 保留旧名 `BR_Symbol` 作为别名，两个字符串指针的偏移为 32 和 40，类别偏移为 48，宽和高偏移为 56 和 64。
- C 调用返回 `BR_OK = 0`、`BR_FAILED = 1` 或 `BR_ROLLBACK_UNCONFIRMED = 2`。例外是 `br_last_error()`，它返回本线程的借用指针，须在下一次调用前复制。收到状态 2 时保留原始诊断，关闭会话，检查模型后再决定是否重试。
- 接口侧的坐标、楼层和截面查询结果、支撑端点偏移均为英尺，带 `Mm` 或 `_mm` 的截面输入为整数毫米。KIT 内部使用毫米。坐标使用工程坐标系，不叠加楼层表的基准偏移。楼层连续性和端点回读容差为 0.01 mm。支持项目标准截面和矩形规格，不读取 RFA 或求解族参数。
- 会话为 64 位不透明值，元素 ID 为有符号 64 位会话内标识。所有结构按 8 字节对齐上限布局。事务名传入 UTF-8，返回的 UTF-16 名称由原生层持有至关闭会话，托管侧立即复制。关闭后不得复用 ID。查询已提交实例时再按原工程、业务键及 GUID 查找，删除或撤销后查不到即报错。
- 写调用失败会阻止继续提交。提交时才开启 Kit 事务组，写入或结束事务失败时调用 `cancelToPos` 恢复到组前位置。若回滚无法确认，`InteropException.RollbackUnconfirmed` 为真，需检查工程后再继续。原生错误用 `br_last_error` 取同线程的 UTF-8 诊断。
- Interop 和 Native 会记住各自收到的首次写入异常并阻止继续提交。`CreateFrame` 在提交前检查暂存数量。取消或异常退出由 `using` 关闭会话并丢弃未提交的草稿。

## 手工对照用例

使用工程副本，准备一组连续结构楼层。为区分梁和斜撑的选型，可为两者选不同截面。以下坐标均为轴线坐标，按 `1 ft = 304.8 mm` 换算。每次从相同初始模型开始，按新增业务构件计数。

| 场景 | 输入 | 预期检查项 |
| --- | --- | --- |
| 默认单层 | 标高 0、10 ft，X=2、Y=2，间距 20 ft，1 层 | 4 柱、4 梁、8 斜撑，共 16 件。柱脚和柱顶分别位于 0 和 3048 mm，梁两端位于 3048 mm。 |
| 三点圆弧梁 | 同高起点 (0,0)、终点 (20,0)、弧上点 (4,8)，单位 ft | 应写入一根半圆梁，弧中点为 (10,10)。弧上点改为 (4,-8) 后弯向另一侧。 |
| 支撑参考标高 | 标高 0、10、20 ft，支撑端点高程 5 和 10 ft。分别传入 0 和 10 ft 标高，不再设参数 | 两次均可提交，支撑归入首层，端点高程保持不变。 |
| 拒绝无效放置 | 分别传入上一事务的类型或标高、柱截面、共线三点、圆弧支撑 | 各次调用均应失败。捕获异常后再提交仍应失败，没有部分构件写入。 |
| 五层柱网 | 至少 5 个连续结构楼层（含层顶共 6 个标高），X=5、Y=5，间距 20 ft，5 层 | 每层 25 柱、40 梁、80 斜撑。整批 125 柱、200 梁、400 斜撑，共 725 件。 |
| 非零起点、多层、含内部跨 | 标高 -10、0、12 ft，X=3、Y=2，间距 20 ft，2 层 | 12 柱、14 梁、28 斜撑，共 54 件。第二层柱从 0 到 12 ft。首层斜撑从 -5 ft 到 0，第二层从 6 ft 到 12 ft。检查中间轴线上的梁和斜撑。 |
| 单个网格点 | 标高 10、20 ft，X=1、Y=1，1 层 | 仅 1 根柱，柱底为 10 ft，柱顶为 20 ft。可发现把输入点 Z 当作柱底的错误。 |
| 标高不足或楼层间断 | 只有一个连续楼层 | 窗体层数上限为 1，代码请求 2 层应被拒绝。 |
| 空截面目录 | 使用默认矩形规格，先取消再确认 | 取消不创建任何截面。确认后只生成实际用到的规格和构件。 |
| 输入边界 | 通过代码设置柱距 5 或 30000 英尺，柱点数 0 或 21，层数超过可用范围 | 仅在其他参数也有效时允许 30000 英尺。其余无效输入均禁止提交。 |
| 重建与撤销 | 先用默认参数生成 16 件，再选择仅梁柱 | 提示替换 16 件。取消保留原框架，确认后剩 4 柱和 4 梁。一次撤销恢复原框架。 |
| 补齐与修改 | 仅有 2 × 2 梁柱的一层，勾选交叉撑，再单独修改材料 | 预计补齐 8 根，再次补齐为 0。修改后核对截面与轴线不变。 |
| 只保留外围 | 3 × 2 柱网，单层，含半层斜撑 | 14 根中删除中间跨 2 根，保留 12 根。 |
| 全部删除 | 在工程副本中搭配手工独立支撑与桁架支撑 | 预览计入手工独立支撑，排除桁架支撑。取消后无改动。 |
| 截面选择 | 柱、梁、斜撑选择不同截面，单独改变梁的选择 | 斜撑的选择保持不变。核对生成后实际关联的三类截面。 |
| 写入失败与撤销 | 模拟中途失效的截面，另在成功建模后执行一次撤销 | 失败时应能追溯原因，无部分构件残留。成功时一次撤销应移除整个批次，原有构件保持不变。 |

默认算例中，沿 X 轴的第一跨有两根斜撑，起点分别为 `(0, 0, 1524)`、`(6096, 0, 1524)` mm，共同终点为 `(3048, 0, 3048)` mm。检查更改参考标高后轴线有无额外平移。沿 Y 轴的第一跨交换 X、Y 坐标即可。

一般情况下，X、Y 是柱点数，各为 1–20，间距范围为 `(5, 30000]` ft。层数 F 为 1–10，至少需要 F 个连续结构楼层。每层共 `B = (X-1)·Y + X·(Y-1)` 跨，整批应有 `F·X·Y` 根柱、`F·B` 根梁和 `2·F·B` 根斜撑（仅梁柱模式为 0）。
