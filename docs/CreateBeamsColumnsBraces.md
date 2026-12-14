# CreateBeamsColumnsBraces 源码迁移

以 `REVIT_SDK_SAMPLES_DIR/CreateBeamsColumnsBraces/CS` 中的 `CreateBeamsColumnsBraces.cs` 和 `CreateBeamsColumnsBracesForm.cs` 为行为基线。BIMBase 端直接使用 `BIMBase.Revit.Interop`，复现按柱网批量生成多层框架的功能。以下数量和坐标由源码推算，待手工对照。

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
using BIMBase.Revit.Interop;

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
| `Command.Execute`、`Transaction` | `CreateFrame` 启动一次 `StructuralTransaction`，同一会话内读取目录、配置参数、提交及回读业务键。 |
| `Initialize` 枚举标高及族类型 | 使用 `Levels` 和 `Symbols`，按结构类别筛选。窗体显示截面类型名和描述，选择对应当前会话内的 ID。 |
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

[手动构建与调用说明](../README.md) · [多层建模示例](../examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cs) · [C ABI](../native/include/bimbase_revit.h) · [C# 接口](../managed/BIMBase.Revit.Interop/StructuralTransaction.cs)

### C# 成员

命名空间为 `BIMBase.Revit.Interop`。示例的 `CreateFrame` 内部只调用一次 `StructuralTransaction.Start`。后续操作使用同一个实例，直到提交或取消完成。以下是签名速查。

| StructuralTransaction 成员 | Native 入口 | 返回值 |
| --- | --- | --- |
| `static Start(string name)` | `br_begin` | `StructuralTransaction`，由调用方负责释放 |
| `Levels` | `br_level` | `IReadOnlyList<LevelInfo>`，启动时复制 |
| `Symbols` | `br_symbol` | `IReadOnlyList<SymbolInfo>`，启动时复制 |
| `Storeys` | `br_level` | 真实楼层的 `Number`、`Base`、`Top` 和 `Height` |
| `RectangularSymbol(category, widthMm, heightMm)` | `br_rectangular_symbol` | `SymbolInfo`，整数毫米规格，延迟至提交时创建 |
| `SetMaterial(instance, material)` | `br_set_material` | 设置暂存构件的 `StructuralMaterial` |
| `GetGeneratedFrameCount()` | `br_frame_count` | 快照中带有有效框架标记的构件数 |
| `PrepareFrameReplacement(confirmedCount)` | `br_prepare_frame` | 在暂存首根构件前选择重建，首次生成传查询所得的 0 |
| `PreviewBraces(options)` | `br_preview_braces` | `BracePreview`，包含影响数量 `Count` 和操作后数量 `Remaining` |
| `StageBraces(preview)` | `br_stage_braces` | 暂存当前会话最后一次有效预览，随后调用 `Commit()` |
| `NewColumn(Point3 point, long symbol, long level)` | `br_new_column` | `long` 临时实例 ID |
| `NewFraming(Point3 start, Point3 end, long symbol, long level, StructuralKind kind)` | `br_new_framing` | `long` 临时实例 ID |
| `SetLevel(long instance, StructuralParameter parameter, long level)` | `br_set_level` | `void`，最后一个参数是标高 ID |
| `SetOffset(long instance, StructuralParameter parameter, double feet)` | `br_set_offset` | `void`，偏移单位为英尺 |
| `Commit()` | `br_commit` | `void`，成功后可查询业务键 |
| `GetInstanceKey(long instance)` | `br_instance_key` | `BusinessKey`，限提交成功后至释放前 |
| `RollBack()` | `br_rollback` | `void`，仅适用于未提交的事务 |
| `Dispose()` | `br_close` | `void`，释放会话及未提交的数据 |
| `InteropException.Status`、`Message` | 失败状态码、`br_last_error` | `int`、`string`，Interop 已复制错误信息 |

`Point3` 的 `X/Y/Z` 和 `LevelInfo.Elevation` 为 `double`。`LevelInfo.Id`、`SymbolInfo.Id`、`SymbolInfo.FamilyId` 均为 `long`。`SymbolInfo.Section` 以及提交后查询的 `BusinessKey` 都包含 `long ClassId` 和 `long DataId`，前者标识截面，后者标识已生成的构件。创建时传入 `SymbolInfo.Id`，不要传 `FamilyId` 或截面业务键。

### 重建和批量管理支撑

- 窗体生成的构件写入 `CreateBeamsColumnsBraces.Frame` 属性，值为构件自身 GUID。两种生成模式及参考工程共用此标记。重建会替换项目中所有标记有效的框架构件。旧版未标记构件、手工构件和单独补齐的支撑不参与替换。
- 支撑管理单独使用一次事务。批量修改及删除覆盖全工程的独立支撑，包括手工创建的支撑。桁架支撑不作为修改或删除目标。修改可单独更换截面、材料或同时更换。编辑时 `Material = null` 保持原值，`FollowStorey` 恢复随层材料。
- 补齐按各楼层的直梁和柱端匹配，从柱底连至对侧梁端，可选 X 形交叉撑。跳过已有半层撑的跨、重复方向和柱端不唯一的跨。起终点 Z 偏移分别叠加到两端。单批最多补齐 10000 根。
- “只保留外围支撑”仅移除两侧都有矩形闭合跨的内部支撑。平面匹配容差为 1 mm。无法匹配楼层、弧形或无法明确判定为内部的支撑会保留。
- 预览不写入模型。重新预览后旧结果失效，空预览不能暂存。提交时复查楼层、构件键、GUID、轴线、标记和独立支撑归属。模型发生相关变化时需重新打开命令。该检查不比较所有材料和截面属性。

```csharp
using var tx = StructuralTransaction.Start("补齐交叉撑");
var preview = tx.PreviewBraces(new BraceOptions(BraceAction.Add, Cross: true));
// Confirm 由调用方实现，展示预计数量并征求确认。
if (preview.Count > 0 && Confirm(preview.Count))
{
    tx.StageBraces(preview);
    tx.Commit();
}
```

### 建模语义

| 上层需要的操作 | 本次实现 | 映射与限制 |
| --- | --- | --- |
| `Transaction.Start`、活动文档 | `StructuralTransaction.Start(name)` → `br_begin` | 取得活动工程的 `BPProjectHandle` 和目录快照。一个命令独占一个会话，须在 BIMBase 主线程调用和释放。 |
| 枚举 `Level` | `Levels` → `br_level` | 结构专业当前楼层表，全楼视图改用组装后的结构楼层表。仅取非夹层的模型楼层。N 个连续楼层按层底升序排列，补最后一层的层顶作为第 N+1 个标高。楼层间有间隙时单独保留前一层的层顶，窗体仅使用从最低层起的连续楼层。 |
| 枚举 `Family` 和 `FamilySymbol` | `Symbols` → `br_symbol` | 按 `PBM_CommonData` 下的 `PBStandardSectionProfile` 业务键去重，筛选有正宽高的截面。每个截面生成柱和结构框架两个类型 ID，梁和斜撑都使用框架类型。按类别和截面类型名分配族 ID。示例直接使用选中类型的 `Id`。 |
| 类型名称与激活 | `SymbolInfo` | `Category` 保存原生枚举，`CategoryName` 用于显示。族名来自截面类型，类型名使用截面描述和数据 ID。已有截面视为 `IsActive=true`，Interop 无需激活操作。矩形规格由 `RectangularSymbol` 显式声明，`IsPending` 为真，`Section` 为零键。仅提交真正使用的规格时才在工程内获取或创建截面。 |
| 点创建柱 | `NewColumn` → `br_new_column` | 接受样例的零 Z 布置点和顶标高，暂存 XY。用最终底、顶标高分别加偏移计算两端坐标及 `PBStructColumn` 的高度。 |
| 线创建梁或斜撑 | `NewFraming` → `br_new_framing` | 直梁由顶标高定位到下方的物理层。斜撑以底标高选物理层，其参考标高需设为相邻顶标高。线端点使用绝对坐标，不随参考标高二次平移。 |
| 五个 `Parameter.Set` | `SetLevel`、`SetOffset` → `br_set_level`、`br_set_offset` | 支持上表中的参数和类型组合。柱和斜撑需跨相邻标高。Interop 两个方法正常返回 `void`，失败则抛出异常。当前参数用于生成轴线及楼层归属，未建立随标高变化自动更新的 Revit 参数约束。 |
| 提交、获取 ID | `Commit`、`GetInstanceKey` → `br_commit`、`br_instance_key` | 提交前复查活动工程、楼层及选中截面。按原顺序创建 `PBStructBrace`、`PBStructBeam`、`PBStructColumn`，默认材料随楼层。用 `addToPBProject` 写入，回读轴线与截面。提交后可查 `BPDataKey` 的 `ClassId` 和 `DataId`。 |
| 取消与释放 | `RollBack`、`Dispose` → `br_rollback`、`br_close` | 提交前只存在暂存数据，取消时直接丢弃。无论成功或异常，都应通过 `using` 或 `finally` 释放会话。 |

### 调用约定与失败处理

- Native 使用 x64 C ABI v2，`br_begin` 的 `abi` 传 `2`，版本不匹配即拒绝打开。目录下标从 0 开始。`BR_Point`、`BR_Level`、`BR_Key`、`BR_Symbol`、`BR_BraceOptions`、`BR_BracePreview` 大小依次为 24、32、16、72、40、16 字节。`BR_Level` 层高偏移为 16，层号偏移为 24。`BR_Symbol` 中两个字符串指针的偏移为 32 和 40，类别偏移为 48，宽和高偏移为 56 和 64。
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
