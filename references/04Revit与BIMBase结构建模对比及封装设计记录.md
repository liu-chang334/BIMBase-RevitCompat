# Revit 与 BIMBase 结构建模对比及封装设计记录

- [1. 按开发问题定位](#1-按开发问题定位)
- [2. 结构梁建模对照](#2-结构梁建模对照)
  - [2.1. 截面与梁类型](#21-截面与梁类型)
    - [2.1.1. 从 BIMBase 标准截面生成族和类型](#211-从-bimbase-标准截面生成族和类型)
    - [2.1.2. 从选定的族类型写回梁实例](#212-从选定的族类型写回梁实例)
  - [2.2. 标高与楼层归属](#22-标高与楼层归属)
    - [2.2.1. Level.Create 与统一标高](#221-levelcreate-与统一标高)
  - [2.3. 梁轴线与构件创建](#23-梁轴线与构件创建)
    - [2.3.1. 点式竖直结构柱](#231-点式竖直结构柱)
  - [2.4. 连续建梁与轴网分跨](#24-连续建梁与轴网分跨)
    - [2.4.1. Grid.Create 与单根轴线](#241-gridcreate-与单根轴线)
  - [2.5. 事务与构件标识](#25-事务与构件标识)
  - [2.6. 菜单交互（后续）](#26-菜单交互后续)
- [3. 架构与文件路由](#3-架构与文件路由)
  - [3.1. 从接口定位改动](#31-从接口定位改动)
  - [3.2. 原生封装层文件职责](#32-原生封装层文件职责)
  - [3.3. 托管互操作层文件职责](#33-托管互操作层文件职责)
- [4. 跨层契约与检查](#4-跨层契约与检查)
  - [4.1. 修改接口或重构时](#41-修改接口或重构时)
  - [4.2. 写入、失败和撤销](#42-写入失败和撤销)
- [5. 开发环境与构建配置](#5-开发环境与构建配置)
- [6. 示例迁移与验收](#6-示例迁移与验收)
  - [6.1. 接入示例](#61-接入示例)
  - [6.2. 对照验证](#62-对照验证)
  - [6.3. 兼容边界](#63-兼容边界)


[开发工作流](../SKILL.md) · [02 原生头解析](02结构模块原生头解析.md) · [03 接口映射](03BIMBase结构模块-Revit2027接口封装清单.md)

## 1. 按开发问题定位

| 问题 | 阅读范围 |
| --- | --- |
| 为什么梁使用族类型、标高和曲线，实例 ID 何时有效 | [§1 梁的语义对照](#1-结构梁建模对照) |
| 某个 SDK 类型、重载或导出函数应放在哪个文件 | [§2 架构与文件路由](#2-架构与文件路由) |
| 如何核对跨语言参数、事务、失败及撤销 | [§3 跨层契约与检查](#3-跨层契约与检查) |
| SDK、程序集、导入库和构建目标在哪 | [§4 开发环境与构建配置](#4-开发环境与构建配置) |
| 如何迁移示例、判断是否完成验证 | [§5 示例迁移与验收](#5-示例迁移与验收) |

本文件记录仓库中的设计选择和实现状态。查找其他构件时，先搜索目标类型和方法。若无对应记录，再查 03 及源码，避免把梁的放置规则套用到其他构件。

## 2. 结构梁建模对照

当前阶段只做非交互建梁。已有封装支持直梁、水平圆弧梁和按已知节点逐跨建梁。沿既有轴网自动识别支座和分跨尚未实现，菜单交互留待后续。

### 2.1. 截面与梁类型

- **Revit 侧**　`Family`（族）、`FamilySymbol`（族类型）和 `FamilyInstance`（族实例）是三个类。`Symbol` 是 `FamilyInstance` 的属性，指向梁使用的族类型。截面形状和尺寸由族定义及参数决定。

```mermaid
flowchart LR
    B1["FamilyInstance<br/>梁 1"] -->|"Symbol 属性"| T1["FamilySymbol<br/>300 × 600 mm"]
    B2["FamilyInstance<br/>梁 2"] -->|"Symbol 属性"| T1
    B3["FamilyInstance<br/>梁 3"] -->|"Symbol 属性"| T2["FamilySymbol<br/>400 × 800 mm"]
    T1 -->|"属于"| F["Family<br/>矩形混凝土梁"]
    T2 -->|"属于"| F

    classDef beam fill:#eff6ff,stroke:#3970af,color:#173d68
    classDef beamType fill:#e7f6f0,stroke:#24846a,color:#155343
    classDef beamFamily fill:#fff4df,stroke:#b88128,color:#71490c
    class B1,B2,B3 beam
    class T1,T2 beamType
    class F beamFamily
```

图中梁 1 和梁 2 共用同一个族类型。梁 3 使用另一种截面规格，三根梁都属于同一个族。

- **BIMBase 结构侧**　工程用 `PBStandardSectionProfile` 保存标准截面，`PBStructBeam` 通过截面业务键关联截面。同一截面可供多个构件复用。

```mermaid
flowchart LR
    B1["PBStructBeam<br/>梁 1 · 构件键 B1"] -->|"截面键 K1"| P1["PBStandardSectionProfile<br/>K1 · 300 × 600 mm"]
    B2["PBStructBeam<br/>梁 2 · 构件键 B2"] -->|"截面键 K1"| P1
    B3["PBStructBeam<br/>梁 3 · 构件键 B3"] -->|"截面键 K2"| P2["PBStandardSectionProfile<br/>K2 · 400 × 800 mm"]

    classDef beam fill:#eff6ff,stroke:#3970af,color:#173d68
    classDef profile fill:#f3efff,stroke:#7956b3,color:#462c77
    class B1,B2,B3 beam
    class P1,P2 profile
```

梁 1 和梁 2 各有自己的构件键 B1、B2，但[写入的截面键](../native/src/kit/MemberWriter.cpp#L155)都是 K1，因此共用一条 300 × 600 mm 的标准截面记录。梁 3 通过 K2 引用另一条记录。图中的 B1～B3 和 K1、K2 都是业务键 `BPDataKey` 的简写，每个键由 `ClassId` 和 `DataId` 组成。

- **封装层**　[按构件类别和截面类型名分组](../native/src/kit/ProjectCatalog.cpp#L126)，用 `FamilySymbol.FamilyId` 表示族。建梁时传入结构框架类别下的类型 ID（`FamilySymbol.Id`），提交时按截面业务键（`FamilySymbol.Section`）取回原生截面。

```mermaid
flowchart LR
    subgraph F["结构框架 · 矩形截面 · FamilyId = 10"]
        T1["FamilySymbol<br/>Id = 21 · Section = K1"]
        T2["FamilySymbol<br/>Id = 22 · Section = K2"]
    end
    B12["梁 1、梁 2"] -->|"选用类型 21"| T1
    B3["梁 3"] -->|"选用类型 22"| T2
    T1 -->|"提交时按 K1 查找"| P1["标准截面 K1<br/>300 × 600 mm"]
    T2 -->|"提交时按 K2 查找"| P2["标准截面 K2<br/>400 × 800 mm"]

    classDef beam fill:#eff6ff,stroke:#3970af,color:#173d68
    classDef beamType fill:#e7f6f0,stroke:#24846a,color:#155343
    classDef profile fill:#f3efff,stroke:#7956b3,color:#462c77
    class B12,B3 beam
    class T1,T2 beamType
    class P1,P2 profile
    style F fill:#fff4df,stroke:#b88128,color:#71490c
```

以梁 1 为例，`FamilyId = 10` 将两个矩形规格归到同一族，`Id = 21` 选中 300 × 600 mm 的类型，`Section = K1` 指向上图中梁 1 和梁 2 共用的工程截面。图中的族 ID 和类型 ID 是当前会话的示例值。

#### 2.1.1. 从 BIMBase 标准截面生成族和类型

封装层在[当前事务](../native/src/application/StructuralTransaction.h#L173)中维护共享目录 `std::deque<kit::FamilySymbolRecord> familySymbols_`。每条 [`br::kit::FamilySymbolRecord`](../native/src/kit/ProjectCatalog.h#L19) 对应一个可选类型，同族的记录共享 `familyId`。这样，插件可以按 Revit 的「族 → 类型」选型，BIMBase 仍按截面业务键保存关联。族 ID 和类型 ID 仅在当前会话有效。

```cpp
struct FamilySymbolRecord {
    BR_Id id, familyId;             // 会话内的类型 ID、族 ID
    int category;                   // 柱或结构框架
    BPDataKey sectionKey;           // BIMBase 原生截面业务键
    std::string sectionGuid;        // 提交时复核截面身份
    std::wstring familyName, name;
    double widthMm, heightMm;       // 截面包围盒尺寸，毫米
};
```

[`readFamilySymbols`](../native/src/kit/ProjectCatalog.cpp#L92) 先按 `BPDataKey` 去重，再从 `GetProfileTypeName()` 取得截面类型名 `familyName`。以下是[生成类型记录的核心循环](../native/src/kit/ProjectCatalog.cpp#L126)。

```cpp
for (int category : {BR_COLUMNS, BR_FRAMING}) {
    auto &familyId = families[{category, familyName}];
    if (!familyId)
        familyId = allocateSessionId();
    result.push_back({allocateSessionId(), familyId, category, key,
                      profile->getGuid().c_str(), familyName, label, width, height});
}
```

- **同族不同规格**　上图两种矩形截面在结构框架类别下共享 `FamilyId`，各有自己的 `Id` 和 `Section`。梁 1、梁 2 共用同一条 300 × 600 mm 类型记录。
- **同一截面跨类别复用**　同一个截面会生成柱和结构框架两条记录，两者的族 ID、类型 ID 分别分配，`Section` 相同。梁和斜撑共用结构框架目录。

#### 2.1.2. 从选定的族类型写回梁实例

1. **传给 C#**　[`toAbiFamilySymbol`](../native/src/abi/CatalogConversion.h#L15) 将 `br::kit::FamilySymbolRecord` 转成 [`BR_FamilySymbol`](../native/include/bimbase_revit.h#L99)，把截面键拆为 `ClassId`、`DataId`，宽高从毫米换算为英尺。[`CopyFamilySymbol`](../managed/BIMBase.Revit.Interop/DB/Document.cs#L79) 将其复制为 C# 的 [`FamilySymbol`](../managed/BIMBase.Revit.Interop/DB/FamilySymbol.cs#L13)。
2. **关联实例与类型**　[`doc.Create.NewFamilyInstance`](../managed/BIMBase.Revit.Interop/Creation/Document.cs#L25) 接收 `FamilySymbol`，向原生层传递其 `Id`。[`StructuralTransaction::stageMember`](../native/src/application/MemberCreation.cpp#L31) 将类型 ID 转成目录下标，校验类别后存入 [`MemberDraft.familySymbolIndex`](../native/src/model/MemberDraft.h#L35)。提交时用 [`familySymbols_[draft.familySymbolIndex]`](../native/src/application/StructuralTransaction.cpp#L97) 找到类型，对应本节 Revit 图中的 `FamilyInstance.Symbol` 引用关系。
3. **绑定原生截面**　[`resolveSectionProfile`](../native/src/kit/ProjectCatalog.cpp#L140) 按 `FamilySymbolRecord.sectionKey` 取回截面并核对 GUID 和尺寸。[`persistMember`](../native/src/kit/MemberWriter.cpp#L143) 通过 `SetTmpRelatedSectionProfile` 和 `SetProfileKey` 将截面绑定到 `PBStructBeam`。写入并回读后，[`MemberIdentity.key`](../native/src/kit/MemberStore.h#L12) 标识新梁，`FamilySymbolRecord.sectionKey` 标识它引用的截面。

**临时矩形类型**　[`doc.Create.RectangularFamilySymbol`](../managed/BIMBase.Revit.Interop/Creation/Document.cs#L79) 创建的类型暂时没有截面业务键。只有提交使用该类型的构件时，才通过 [`PBStructBeam::GetOrCreateBeamSect`](../native/src/kit/ProjectCatalog.cpp#L154) 按宽高取得或创建截面。

### 2.2. 标高与楼层归属

- **Revit 侧**　`Level` 表示标高基准。建梁时分别传入参考标高和定位曲线，曲线端点包含实际高程。
- **BIMBase 结构侧**　`PBStorey` 以层底标高和层高定义一个结构楼层。梁写入工程时需要明确所属楼层。
- **封装层**　由层底标高和层高计算 `StoreyInfo.Base`、`Top`。当同一标高既是下层层顶又是上层层底时，按[当前规则](../native/src/model/MemberDraft.cpp#L37)将梁归入下层，端点高程保持不变。

#### 2.2.1. Level.Create 与统一标高

**Revit 契约。** 本机 [2027.3 SDK 帮助](../../../Revit%202027.3%20SDK/RevitAPI.chm) 的 `Level.Create` 主题（程序集 27.3.0.0）、安装版 `RevitAPI.xml` 第 210561 行和程序集 27.0.4.0 元数据均指向唯一的静态重载 [Level.Create(Document, double)](https://help.autodesk.com/cloudhelp/2027/ENU/Revit-API-MainReference/files/html/d661b7cd-dec8-6ae6-a753-b14ac2568772.htm)。`Level → DatumPlane → Element` 表示带元素身份的水平基准。方法在可写文档事务中接收英尺高程并返回新标高，帮助页列出空参数异常。[AutoRoute](../../../Revit%202027.3%20SDK/Samples/AutoRoute/CS/Command.cs#L162) 使用零高程，[FrameBuilder](../../../Revit%202027.3%20SDK/Samples/FrameBuilder/CS/FrameData.cs#L416) 按绝对高程连续创建并将新 ID 交给独立的 `ViewPlan.Create`，[LevelsProperty](../../../Revit%202027.3%20SDK/Samples/LevelsProperty/CS/Command.cs#L159) 另行命名。

**创建路径。** [Level.Create](../managed/BIMBase.Revit.Interop/DB/Level.cs) 经 `Transaction.Write → br_create_level → StructuralTransaction::createLevel` 暂存。[DatumLevel.cpp](../native/src/model/DatumLevel.cpp) 将工程 Z 高程从英尺换算为毫米，按“标高 1、标高 2……”寻找空闲名称。允许零值、负值和任意创建顺序。为避免 KIT 按高程检索时出现歧义，已有和暂存的统一标高间距须大于 0.03 mm。这是本兼容层的限制。未提供共享坐标转换、标高线、平面视图或后续名称编辑。

**身份和约束。** [统一标高模块](02结构模块原生头解析.md#24-统一标高与结构楼层) 的 `BPLevelData` 可独立存在。创建时不改楼层表，也不假定层高。v4 的 `br_level` 先返回原结构边界，再返回持久化的统一标高。[Document](../managed/BIMBase.Revit.Interop/DB/Document.cs) 先构造 `Storeys`，再按高程及 ID 排序生成 `Levels`。两者都是事务开始时的快照，暂存标高通过返回值引用。统一标高与等高的结构边界使用不同会话 ID。构件使用统一标高时，按 0.01 mm 几何容差查找唯一结构边界，再沿用梁、柱或支撑的约束规则。无匹配或多匹配时拒绝放置。这里只确定放置归属，未建立跨事务标高联动关系。

**写入与恢复。** `br_commit` 复核原工程和统一标高快照，在同一撤销组内先写标高，再写构件。支撑批处理单独提交。[DatumStore.cpp](../native/src/kit/DatumStore.cpp) 刷新管理器，调用 `BPLevelDataManager::getInstace().addLevelData(project, elevationMm, name, false)`。每次调用后复核工程，按名取得新业务键，独立枚举工程 `BPLevelData` 行，核对新旧键、GUID、名称和高程。写入异常时按原撤销位置恢复，再刷新缓存并核对原快照。恢复无法确认时返回 `BR_ROLLBACK_UNCONFIRMED`。

**验证状态。** 已静态核对 SDK、导入符号与源码。仍需编译两个托管目标及 x64 Release 原生层，在宿主副本验证无楼层时单独创建、同一事务多次创建、重开工程后的高程与身份、重复输入、混合构件写入、工程切换、失败恢复、单步撤销和重做。重点比对工程数据与管理器缓存，以及是否出现意外楼层或视图。

### 2.3. 梁轴线与构件创建

- **Revit 侧**　`Document.Create.NewFamilyInstance(Curve, FamilySymbol, Level, StructuralType)` 用定位曲线放置族实例。`StructuralType.Beam` 指定梁，直梁轴线由 `Line.CreateBound` 生成。
- **BIMBase 结构侧**　梁有专用对象 `PBStructBeam`。当前直梁实现用 `SetPosition` 设置两端点，关联楼层和截面后调用 `addToPBProject` 写入工程。
- **封装层**　[`doc.Create.NewFamilyInstance`](../managed/BIMBase.Revit.Interop/Creation/Document.cs#L25) 通过 `StructuralType.Beam` 创建梁。轴线使用 `Line` 或水平 `Arc`，原生层将英尺换算为毫米，提交时[写入直线或圆弧](../native/src/kit/MemberWriter.cpp#L143)。

**当前曲线重载的边界**

| 输入 | 当前处理 | 复核要点 |
| --- | --- | --- |
| `StructuralType.Beam` 与 `Line` | 以绝对端点调用 `SetPosition`，参考标高优先取相邻下层 | 端点高程只换算一次，梁截面高度低于所属层高 |
| `StructuralType.Beam` 与水平 `Arc` | 由 [AxisGeometry.cpp](../native/src/kit/AxisGeometry.cpp) 拟合三点圆弧，取有向弧的半程点，调用 `SetStartEndOrMiddle` | 第三点为弧上点，可能偏离半程点。回读两端、弧型及半程点，检查弯向 |
| `StructuralType.Brace` 与 `Line` | 用参考标高和轴线高程判断相邻楼层，保留端点绝对坐标 | 同时覆盖传层底和层顶两种情况。旧 `NewFraming` 接口仍显式设置支撑参考标高 |
| 弧形支撑、倾斜圆弧梁、退化轴线、跨会话类型或标高 | 拒绝输入并保留写入失败 | 即使调用方捕获异常，后续提交仍应失败 |

点式柱见下一节。03 §4.1 中的地基梁属于另一条专业路径。上述范围描述当前代码，宿主验证情况见 §6。

#### 2.3.1. 点式竖直结构柱

**Revit 契约。** [本机 2027.3 帮助](../../../Revit%202027.3%20SDK/RevitAPI.chm)（27.3.0.0）、安装版 `RevitAPI.xml` 第 289135 行和程序集 27.0.4.0 元数据均将 [XYZ 重载](https://help.autodesk.com/cloudhelp/2027/ENU/Revit-API-MainReference/files/html/5cc3f69b-7782-8e4c-2b4e-4fe4495217ae.htm) 归于 `Autodesk.Revit.Creation.ItemFactoryBase`，由 `Creation.Document` 继承。可写事务内选用本工程已激活的 `OST_StructuralColumns` 族类型和标高，传 `StructuralType.Column`，返回具有元素身份的 `FamilyInstance`。类型未激活、类型或标高不在文档中可引发参数异常，调用方还应考虑创建失败返回空值的情况。按[开发指南表 32](https://help.autodesk.com/cloudhelp/2024/ENU/Revit-API/files/Revit_API_Developers_Guide/Revit_Geometric_Elements/Family_Instances/Revit_API_Revit_API_Developers_Guide_Revit_Geometric_Elements_Family_Instances_FamilyInstances_html.html)，Revit 默认向上延伸到下一标高，缺少可用标高时采用默认柱高。

**示例与约束。** [FrameBuilder](../../../Revit%202027.3%20SDK/Samples/FrameBuilder/CS/FrameBuilder.cs#L178) 传层底，[CreateBeamsColumnsBraces](../../../Revit%202027.3%20SDK/Samples/CreateBeamsColumnsBraces/CS/CreateBeamsColumnsBraces.cs#L331) 先传层顶，两者均传零 Z，再显式设置柱端标高和偏移。[StructSample](../../../Revit%202027.3%20SDK/Samples/StructSample/CS/Command.cs#L249) 使用墙定位线上的点，并另行旋转。当前只覆盖竖直柱放置。兼容层约定 Z 为 0 或与所选结构边界高程相差不超过 0.01 mm，其他高差用 `SetOffset` 表达，不推断任意 Z 的含义。

**接口与身份。** [ItemFactoryBase.cs](../managed/BIMBase.Revit.Interop/Creation/ItemFactoryBase.cs) 经 `Transaction.Write` 核对坐标、类型、用途和标高快照。柱类型可来自工程截面或已登记的临时矩形，无需加载 RFA 或单独激活。经 `br_new_family_instance_at_point` 进入 [createFamilyInstance(BR_Point, …)](../native/src/application/MemberCreation.cpp)，按会话 ID 查目录，长度从英尺转成毫米，暂存草稿。失败抛异常并阻止提交。[FamilyInstance](../managed/BIMBase.Revit.Interop/DB/FamilyInstance.cs) 保存原始选型、参考标高和插入点 `Location`，点式柱的 `Curve` 为空。快照不跟随后续参数变化，`Id` 仅限当前会话，提交后在释放前用 `GetInstanceKey` 按键和 GUID 复核。

**楼层推导。** [assignColumnLevels](../native/src/model/MemberDraft.cpp) 只使用结构边界目录。统一标高先按 §2.2.1 唯一匹配。层底默认取本层层顶，楼层共用边界时向上放置。独立层顶允许暂存，须在提交前显式补齐相邻底顶约束，不能越过断层或凭空设定柱高。旧 `NewColumn → br_new_column` 共用草稿，保留零 Z 和显式约束。两者均可通过 `doc.SetLevel`、`doc.SetOffset`、`doc.SetMaterial` 修改草稿。提交预检要求底顶属于同一实际楼层，分别加上偏移后的柱高须有限且大于 0.01 mm。

**入库与核验。** [提交](../native/src/application/StructuralTransaction.cpp) 复核工程、楼层和截面，在撤销组内由 [MemberWriter](../native/src/kit/MemberWriter.cpp) 创建 `PBStructColumn`，设置柱高、竖向端点、物理层号、截面和材料，调用 `addToPBProject`。按业务键回读对象类型、端点、柱高、层号、截面、材料、GUID 和三维图形。异常沿用撤销组恢复和回滚未确认诊断。当前无跨事务标高联动、斜柱、跨层约束或任意族参数求解。已静态核对声明和导入符号，[用例](../tests/ApiTests/Creation/ItemFactoryBase/NewFamilyInstance.cs) 待编译及宿主验证，需另核对共用边界、统一标高、存盘重开、切换工程与撤销重做。

### 2.4. 连续建梁与轴网分跨

- **Revit 侧**　`Grid.Curve` 提供轴线位置。沿轴网布梁还需根据柱、结构墙和已有梁等支座确定各跨，每跨对应一个梁实例。
- **BIMBase 结构侧**　每根 `PBStructBeam` 对应一段梁轴线。当前框架模块使用预先计算的节点，按相邻节点生成各跨。
- **封装层**　`doc.Create.NewFamilyInstance` 只接收单跨数据，分跨由上层的 [FramePlan](../examples/CreateBeamsColumnsBraces/Model/FramePlan.cs#L32) 处理。后续接入既有轴网时，先识别支座并沿轴线排序，再逐跨建梁。

#### 2.4.1. Grid.Create 与单根轴线

**声明和效果。** 本机 [2027.3 帮助](../../../Revit%202027.3%20SDK/RevitAPI.chm)（27.3.0.0）与安装版 `RevitAPI.dll`（27.0.4.0）元数据、XML 第 161797～161863 行一致。`Grid → DatumPlane → Element` 表示以直线或圆弧定位的项目基准。`Grid.Create(document, line/arc)` 需要项目文档和水平曲线，每次返回一根轴线。空参数和非水平输入分别对应参数空值及参数无效异常。`Name` 继承自 `Element`，`Curve` 与 `IsCurved` 由 `Grid` 声明。参见 [GridCreation 两种重载](../../../Revit%202027.3%20SDK/Samples/GridCreation/CS/CreateGridsData.cs#L276) 和[首根改名](../../../Revit%202027.3%20SDK/Samples/GridCreation/CS/CreateOrthogonalGridsData.cs#L313)。

**几何与轴号。** [Grid.cs](../managed/BIMBase.Revit.Interop/DB/Grid.cs) 在 `Transaction.Write` 中传递有向曲线。[GridDraft.cpp](../native/src/model/GridDraft.cpp) 将英尺绝对坐标一次转为毫米，不叠加楼层标高。允许与起点相差至多 0.01 mm 的高程噪声，弦长及弧上点到弦所在直线的距离须大于 0.01 mm。[AxisGeometry.cpp](../native/src/kit/AxisGeometry.cpp) 按起点、内点、终点拟圆，取有向半程点传给 KIT。读取时还原为英尺，弧上点可以与输入点不同。

首次创建时记录全工程轴线主号及组合显示名，同批新增轴号也参与查重。采用 [SDK 示例](../../../Revit%202027.3%20SDK/Samples/GridCreation/CS/Validation.cs#L248) 的区分大小写比较。首根从 1 起找空号，后续延续上根当前轴号的数字后缀或纯大写、纯小写拉丁字母序列。其他格式从 1 起避让。此规则不跨事务保存 Revit 编号历史。只允许在提交前改本批轴线的主号，重复或无效写入会中止本次事务。

**对象与事务。** [GridPlan](../native/src/application/GridPlan.h) 分开保存会话 ID、草稿下标和提交后的业务键、GUID。标高、构件、轴线可在同一撤销组内依次写入，支撑批处理独占事务。[GridStore.cpp](../native/src/kit/GridStore.cpp) 从工程数据复核已有轴网模型、轴号和图形快照，在撤销组中核对默认模型，使用 `PBAxisElement::SetStartEndMiddle`、`SetName` 和 `addToProject(project, modelId)` 创建业务对象。调用 `finishTransaction` 后仍在失败恢复保护内，检查新增键、GUID、名称、两端、弧向、轴头及图形绑定。失败时回到原撤销位置并比对快照，无法确认则返回 `BR_ROLLBACK_UNCONFIRMED`。

**有效期和边界。** 提交前属性读草稿，提交后在原会话内按键和 GUID 重读工程数据。查询失败不会重新提交。回滚、释放或原工程不再活动时禁止读取。依赖已存在且可解析的默认轴网模型。未开放跨事务查询和改名、多段轴线、轴线集、独立楼层模型同步、视图范围及标注控制。轴头使用两端可见的默认设置。

**验证状态。** 本次仅静态核对。后续在工程副本检查无结构楼层、正反向直线、非零高程、偏离半程的弧上点、优弧、重复主号和中文轴号。覆盖与标高及构件混合提交、切换工程、写入失败后的恢复、单步撤销与重做、重开工程后基线及轴头显示。另回归共用拟圆路径的弧梁。

### 2.5. 事务与构件标识

- **Revit 侧**　`Transaction` 控制文档修改。`NewFamilyInstance` 成功后即可取得实例及其 `Element.Id`，事务回滚会撤销本次创建。
- **BIMBase 结构侧**　原生事务组将整批构件作为一次撤销操作。构件写入工程后取得 `BPDataKey`，由 `ClassId` 和 `DataId` 组成。
- **封装层**　用 `Transaction.Start` 开启事务，通过 `tx.Document.Create.NewFamilyInstance` 暂存构件。返回的 `FamilyInstance.Id` 是临时 ID。`tx.RollBack()` 丢弃暂存数据，`tx.Commit()` 批量写入。提交成功后、释放事务前，用 [tx.Document.GetInstanceKey](../managed/BIMBase.Revit.Interop/DB/Document.cs#L117) 将临时 ID 映射为构件的 `BusinessKey`。

### 2.6. 菜单交互（后续）

- **Revit 侧**　`RevitCommandId.LookupPostableCommandId` 将 `PostableCommand.Beam` 解析为命令标识。`UIApplication.CanPostCommand` 和 `PostCommand` 分别负责检查和投递，后续拾取与绘制由 Revit 接管。
- **BIMBase 结构侧**　需要宿主提供类似 `Lookup` 的原生命令查询能力，并由原生绘梁工具处理用户交互。
- **封装层**　待查询能力可用后，将 Revit 梁命令 `ID_OBJECTS_BEAM` 映射到 BIMBase 绘梁命令，封装查询、检查和投递。

## 3. 架构与文件路由

```mermaid
flowchart LR
    L["示例插件 Host 命令入口"] --> A["示例插件 · 窗体和业务逻辑"]
    A --> B["互操作层 · C# API 与 LibraryImport"]
    B --> C["封装层 · C++ Native DLL"]
    C --> D["原生层 · BIMBase KIT C++ API"]
```

### 3.1. 从接口定位改动

C# 公开入口相对于 [managed/BIMBase.Revit.Interop/](../managed/BIMBase.Revit.Interop/)，分部文件都在 [Interop/](../managed/BIMBase.Revit.Interop/Interop/) 下，C++ 路径相对于 [native/src/](../native/src/)。先确定调用方看到的类型，再按 `EntryPoint` 的导出名查找原生实现。

| 意图 | C# 公开入口 | Interop 分部文件 | C++ 导出文件 | 主要实现位置 |
| --- | --- | --- | --- | --- |
| 事务、释放与错误 | `DB/Transaction.cs`、`Exceptions/InteropException.cs` | `NativeMethods.cs` | `abi/TransactionApi.cpp`、`abi/ApiCall.h` | `application/StructuralTransaction.cpp`、`kit/UndoGroup.h` |
| 查目录、实例键 | `DB/Document.cs` | `NativeMethods.Document.cs` | `abi/DocumentApi.cpp` | `kit/ProjectCatalog.cpp`、`abi/CatalogConversion.h`、`kit/MemberInventory.cpp` |
| 创建统一标高 | `DB/Level.cs` | `NativeMethods.Document.cs` | `abi/DocumentApi.cpp` | `application/StructuralTransaction.cpp`、`model/DatumLevel.cpp`、`kit/DatumStore.cpp` |
| 创建轴线、改名与读取 | `DB/Grid.cs` | `NativeMethods.Grid.cs` | `abi/GridApi.cpp` | `application/GridCreation.cpp`、`model/GridDraft.cpp`、`kit/AxisGeometry.cpp`、`kit/GridStore.cpp` |
| 创建实例、声明临时类型 | `Creation/ItemFactoryBase.cs`、`Creation/Document.cs` | `NativeMethods.Creation.cs` | `abi/CreationApi.cpp` | `application/MemberCreation.cpp`、`model/MemberDraft.cpp`、`kit/MemberWriter.cpp` |
| 标高、偏移和材料 | `DB/Document.Parameters.cs` | `NativeMethods.Document.cs` | `abi/DocumentApi.cpp` | `application/MemberCreation.cpp`、`kit/MemberWriter.cpp` |
| 框架替换 | `DB/Document.Frame.cs` | `NativeMethods.Document.cs` | `abi/DocumentApi.cpp` | `application/FrameOperations.cpp`、`kit/MemberInventory.cpp` |
| 支撑预览和批量操作 | `DB/Document.Braces.cs` | `NativeMethods.Braces.cs` | `abi/BracesApi.cpp` | `application/FrameOperations.cpp`、`model/BraceLayout.cpp`、`kit/MemberStore.h` |

以**创建梁**为例，`br_new_family_instance()` 进入 `StructuralTransaction::createFamilyInstance()`，根据轴线和标高生成 `MemberDraft`。调用 `br_commit()` 后，事务复核工程及截面，在 `runInUndoGroup()` 中调用 `insertMember()`。回读成功后以 `MemberIdentity` 保存业务键和 GUID。

### 3.2. 原生封装层文件职责

`native/` 生成 `BIMBase.Revit.Native.dll`。`include/` 保存对外的 C ABI，`src/` 按职责划分内部实现。各目录和文件在 [CMakeLists.txt](../native/CMakeLists.txt) 中显式列出，Visual Studio 按相同的目录结构分组。

| 文件 | 定位 | 主要职责 |
| --- | --- | --- |
| [bimbase_revit.h](../native/include/bimbase_revit.h) | C ABI 公共接口 | 声明 `br_*` 导出函数，定义 ABI 版本、状态码、会话句柄和跨语言结构体。接口变更时同步核对 C# 端的 [NativeMethods 分部声明](../managed/BIMBase.Revit.Interop/Interop/)。 |
| [abi/TransactionApi.cpp](../native/src/abi/TransactionApi.cpp) · [ApiCall.h](../native/src/abi/ApiCall.h) | `br::abi` 会话管理 | 管理当前会话，检查主线程、重入及句柄，将异常转换为状态码和错误信息。查询或预览失败后仍可继续编辑，写入失败后保留首次诊断。 |
| [DocumentApi.cpp](../native/src/abi/DocumentApi.cpp) · [CreationApi.cpp](../native/src/abi/CreationApi.cpp) · [BracesApi.cpp](../native/src/abi/BracesApi.cpp) | `br::abi` 业务入口 | 分别对应 C# 的 `NativeMethods.Document.cs`、`NativeMethods.Creation.cs` 和 `NativeMethods.Braces.cs` 文件。[CatalogConversion.h](../native/src/abi/CatalogConversion.h) 负责标高及族类型的单位和字段转换。 |
| [application/StructuralTransaction.h](../native/src/application/StructuralTransaction.h) · [实现](../native/src/application/StructuralTransaction.cpp) | `br::application` 建模事务 | 绑定工程，持有目录和草稿，控制提交、回滚及提交后的实例键查询。 |
| [MemberCreation.cpp](../native/src/application/MemberCreation.cpp) · [FrameOperations.cpp](../native/src/application/FrameOperations.cpp) | `br::application` 建模操作 | 按 ID 查找标高和类型，暂存构件及参数。[FrameEditPlan](../native/src/application/FrameEditPlan.h) 保存原始快照，区分框架替换与支撑批处理。 |
| [model/MemberDraft.cpp](../native/src/model/MemberDraft.cpp) · [BraceLayout.cpp](../native/src/model/BraceLayout.cpp) | `br::model` 建模规则 | 换算长度、匹配相邻标高、校验柱端约束、规划支撑和识别内部跨。这里只依赖基础校验、公共数据类型和标准库。 |
| [kit/BimBaseSdk.h](../native/src/kit/BimBaseSdk.h) · [ProjectCatalog.cpp](../native/src/kit/ProjectCatalog.cpp) | `br::kit` 工程与目录 | 集中处理 SDK 头文件顺序，读取和复核结构楼层与标准截面。 |
| [MemberInventory.cpp](../native/src/kit/MemberInventory.cpp) · [MemberWriter.cpp](../native/src/kit/MemberWriter.cpp) | `br::kit` 构件读写 | 采集快照、校验删除范围、写入并回读构件。使用 [AxisGeometry.cpp](../native/src/kit/AxisGeometry.cpp) 拟合圆弧，[UndoGroup.h](../native/src/kit/UndoGroup.h) 管理撤销组和失败恢复。 |
| [core/SessionId.h](../native/src/core/SessionId.h) · [Validation.h](../native/src/core/Validation.h) | `br` 公共基础代码 | 共用一个递增 ID 序列，统一条件检查和回滚异常。 |

**如何定位改动**

- 从 C# 的 `LibraryImport` 查找同名 `br_*` 函数。导出层处理参数和结果，事务层组织操作。纯几何和约束计算放入 `model/`，需要访问原生对象的读写放入 `kit/`。保持 `model/` 和 `core/` 独立于 KIT。
- C++ 类型使用 `PascalCase`，函数和变量使用 `lowerCamelCase`，常量以 `k` 开头，类的私有数据成员以 `_` 结尾。保留 C 接口的 `br_*` 和 `BR_*` 命名。
- 区分会话 ID（`familySymbolId`）、目录下标（`familySymbolIndex`）和工程业务键（`sectionKey`）。尺寸、偏移和容差在内部使用毫米，字段用 `Mm` 标识，跨接口单位以公共头文件为准。

### 3.3. 托管互操作层文件职责

互操作层代码位于 `managed/BIMBase.Revit.Interop/`，程序集名称仍为 `BIMBase.Revit.Interop.dll`。命名空间以 `BIMBase.Structure` 为根，按 Revit SDK 的类型归属组织目录。例如 `Autodesk.Revit.Creation.Document` 对应 `BIMBase.Structure.Creation.Document`。同名的 `DB.Document` 表示工程，`Creation.Document` 通过工程的 `Create` 属性访问。

| 文件 | 定位 | 主要职责 |
| --- | --- | --- |
| [Interop/](../managed/BIMBase.Revit.Interop/Interop/) | 原生 DLL 调用接口 | `NativeMethods` 按事务与诊断、文档、创建、轴线、支撑拆成分部文件，保留 `[LibraryImport]` 声明和 ABI 布局。调用失败后立即复制原生诊断并抛出 [InteropException](../managed/BIMBase.Revit.Interop/Exceptions/InteropException.cs)。 |
| [LibraryImportAttribute.net48.cs](../managed/BIMBase.Revit.Interop/LibraryImportAttribute.net48.cs) | net48 编译期兼容 | 补充 .NET Framework 4.8 缺少的特性声明。[项目文件](../managed/BIMBase.Revit.Interop/BIMBase.Revit.Interop.csproj)启用 SDK 的源生成器和转发模式。现代 .NET 构建排除此文件。 |
| [DB/Transaction.cs](../managed/BIMBase.Revit.Interop/DB/Transaction.cs) | `DB.Transaction` | 开启与释放会话，检查线程并管理提交、回滚和首次写入异常。 |
| [DB/Document.cs](../managed/BIMBase.Revit.Interop/DB/Document.cs) | `DB.Document` | 提供目录快照、`Create` 入口和业务键查询。[参数](../managed/BIMBase.Revit.Interop/DB/Document.Parameters.cs)、[框架替换](../managed/BIMBase.Revit.Interop/DB/Document.Frame.cs)和[支撑批处理](../managed/BIMBase.Revit.Interop/DB/Document.Braces.cs)分文件维护。 |
| [Creation/ItemFactoryBase.cs](../managed/BIMBase.Revit.Interop/Creation/ItemFactoryBase.cs) | `Creation.ItemFactoryBase` | 保存文档引用，声明点式 `NewFamilyInstance`。 |
| [Creation/Document.cs](../managed/BIMBase.Revit.Interop/Creation/Document.cs) | `Creation.Document` | 继承点式重载，实现曲线 `NewFamilyInstance`、`NewColumn`、`NewFraming` 和 `RectangularFamilySymbol`。 |
| [DB/](../managed/BIMBase.Revit.Interop/DB/) | `DB` 通用类型 | 标高、楼层、族类型、实例、业务键、点和曲线各自独立成文件。 |
| [DB/Structure/](../managed/BIMBase.Revit.Interop/DB/Structure/) | `DB.Structure` 结构专业类型 | 维护 `StructuralType` 等结构枚举、支撑批处理选项和预览结果。 |

读取标高时，`Transaction.Start(name)` 调用 `NativeMethods.Begin()` 获取标高数量。`DB.Document` 初始化时按索引调用 `NativeMethods.Level()`，生成 `Levels` 与 `Storeys` 两套只读数据。后续通过 `tx.Document.Levels[i]` 读取缓存。

按 SDK 的类型归属放置公共 API，普通类型各自成文件，同一类型中职责相对独立的操作可以拆成 `partial` 文件。区分代码命名空间、程序集名和原生 DLL 名。新增文件时核对 [Interop 构建清单](../managed/BIMBase.Revit.Interop/CMakeLists.txt)，保留不同目标框架的条件编译。

## 4. 跨层契约与检查

### 4.1. 修改接口或重构时

| 项目 | 当前约定与检查动作 |
| --- | --- |
| ABI 与版本 | Interop 请求 v6，Native 接受 v2～v6。v2、v3 只枚举结构边界，v4 起包含统一标高。v5 新增 `br_create_grid`、`br_set_grid_name`、`br_grid`，复用 80 字节的 `BR_Curve`。v6 新增 `br_new_family_instance_at_point`，按值传递 24 字节的 `BR_Point`，保留旧入口与布局。宿主需提供 `BPLevelDataModule.dll`、`PBCommonAxisManager.dll` |
| 布局和调用 | Windows x64。逐一核对数值宽度、符号、枚举值、对齐、字段顺序、指针方向和 `ref/out`。例如 `BR_Session` 对应 `ulong`，`BR_Id` 对应 `long`。变更结构时检查原生 `static_assert` 及托管布局 |
| 字符串和异常 | 事务名、线程诊断使用 UTF-8。族名、类型名和轴号使用 UTF-16。`br_grid` 借出的轴号由会话持有，必须在下次调用前复制。C++ 异常在导出边界转为状态码，失败后在下次原生调用前复制 `br_last_error()` |
| 单位和坐标 | 坐标、偏移和标高等接口长度用英尺，KIT 内部用毫米，`1 ft = 304.8 mm`。明确标记 `Mm` 或 `_mm` 的截面输入用整数毫米。区分绝对坐标与相对标高的偏移 |
| 身份和生命周期 | 仅在当前会话中使用类型、标高、轴线、实例和预览 ID。提交前核对活动工程及所用目录。提交后按业务键与 GUID 复核实例，防止删除、替换、撤销后引用失效对象 |

具体结构体大小、字段偏移和兼容分支见[示例调用约定](../docs/CreateBeamsColumnsBraces.md#调用约定与失败处理)。仅重构时比较变更前后的签名、错误语义、调用方及构建清单，查找旧文件名、失效链接和反向依赖。

### 4.2. 写入、失败和撤销

1. 在 BIMBase 主线程用 `using` 管理 `Transaction.Start(name)`。同一时间只允许一个活动会话，避免重入。查询和预览使用只读路径，输入校验失败后仍可修正预览。
2. 写入沿 `Transaction.Write`、`invokeWrite` 暂存。托管侧和原生侧各自记录首次写入失败，避免上层吞掉异常后提交部分构件。取消时丢弃草稿。
3. 提交时复查楼层、类型及相关快照，在一个 KIT 撤销组中写入并回读。框架替换和支撑批处理互斥。重建只移除标记与 GUID 匹配的构件，独立支撑批处理可能涉及手工构件，排除桁架所属支撑。
4. 写入异常时尝试恢复原撤销位置。收到 `BR_ROLLBACK_UNCONFIRMED` 后保留诊断、关闭会话并检查工程，避免自动重试。若提交已经成功，随后查询业务键失败，应单独报告查询错误，避免重复创建。
5. 在原线程释放会话，工程切换或关闭后也要处理释放。目录指针和临时 ID 随会话失效。

## 5. 开发环境与构建配置

本机路径统一维护在 [.vscode/settings.json](../.vscode/settings.json)。

| 用途 | 当前配置 |
| --- | --- |
| BIMBase 原生 SDK | `D:/Kit`，由 `BIMBASE_SDK_ROOT` 指定 |
| C++ 头文件 | `PublicAPI` 和 `Depend/include` 下的实际包含目录，见 `C_Cpp.default.includePath` |
| x64 Release 导入库 | `BIMBASE_SDK_LIB_DIRS` 包含 `Libs/Release`、`Depend/Lib/X64/release/BIMBase` 及其 `P3DCore`、`Share` 子目录 |
| BIMBase 宿主 | 本机 BIMBase KIT 2027，`BPApp.dll` 的产品版本为 `ChangeSet_75971` |
| Revit 宿主和程序集 | `REVIT_API_DIR` 指向本机 Revit 2027 安装目录。已核对 `RevitAPI` 和 `RevitAPIUI` 为 `27.0.4.0`，`PublicKeyToken=null` |
| 候选插件清单 | `REVIT_SDK_SAMPLES_DIR` 指向 `D:/Revit 2027.3 SDK/Samples`。从 `REVIT_SDK_SAMPLES_INDEX` 查阅 `SamplesIndex.htm`，从 `REVIT_SDK_SAMPLES_SOLUTION` 打开 `SDKSamples.sln` |

本机 CMake 默认构建 C++ Native 封装层、C# Interop 互操作层、`examples/` 下的示例插件，以及 `tests/` 下的 API 测试宿主和用例。BIMBase 端选择 .NET Framework 4.8 x64，构建时指定 `INTEROP_TARGET_FRAMEWORK=net48`。`BUILD_API_TESTS` 独立于 `BUILD_EXAMPLES`，仅在启用 net48 Interop 时生效。Revit SDK 的源码和原始运行结果用于比对，BIMBase 工程无需引用 Autodesk 程序集。

以上版本信息来自原研发记录。每次涉及 SDK 差异时，依据本机实际版本、路径和用户指定的目标复核。Revit 2027.3 SDK 的 `RevitAPI.chm` 位于 Samples 的上级目录，安装目录中的 XML 和程序集可辅助比对。若版本不同，要注明各自来源。

- [根 CMake](../CMakeLists.txt) 选择 MSVC x64 Release。[Native 构建配置](../native/CMakeLists.txt) 使用 C++17，集中维护导入库和头文件搜索目录。KIT 部分头文件使用 CP936，本仓库含中文的 C/C++ 文件保留 UTF-8 BOM。
- [Interop 构建配置](../managed/BIMBase.Revit.Interop/CMakeLists.txt) 支持 `net48` 和 `net10.0-windows`。当前宿主示例使用 `net48`，按目标选用配套程序集，构建中间产物及输出放入已忽略的目录。
- 需要确认原生函数能否链接时，查看声明、实际宏展开或基类、目标对应的 x64 Release 导入库。可通过 `dumpbin /LINKERMEMBER:1` 核查符号。内联、工厂宏、虚调用需按实际实现判断。导入符号与宿主执行结果分别记录。

## 6. 示例迁移与验收

单个兼容接口可以先按 [API 测试指南](../docs/ApiTests.md) 验证。BIMBase 只注册 [ApiTestHost](../tests/ApiTestHost/)，由 `BRT` 选择用例、`BRR` 按 ID 重跑。[ApiTests](../tests/ApiTests/) 引用配套 Interop，宿主按内容版本加载用例字节并在命令线程同步执行。只改用例可在软件运行时发布，修改宿主或底层则需关闭软件重新安装。

[Level.Create 用例](../tests/ApiTests/DB/Level/Create.cs) 在提交后新开会话，按高程检查标高目录，并独立核对结构楼层。会话 ID 不用于跨事务匹配。离线测试覆盖反射发现、DLL 替换、异常日志和管理器交互。标高落库及撤销结果需在 BIMBase 工程副本中核验。

### 6.1. 接入示例

每个示例在自己的子目录下维护入口。以 [梁柱支撑示例](../examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cs) 为例，`Host/` 注册 BIMBase 功能区并响应命令，`UI/` 收集参数和确认范围，`Model/` 负责参数校验及坐标计算。插件通过 `Transaction.Start` 启动事务，从 `tx.Document` 读取工程目录并通过 `doc.Create` 创建构件。

每个测试插件放在 `examples/<插件名>/`。根工程通过 `add_subdirectory(examples)` 引入 [examples/CMakeLists.txt](../examples/CMakeLists.txt)，在这份清单中逐个 `include` 各子目录的[插件专属 .cmake](../examples/CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cmake)。插件配置调用 `bimbase_add_example` 注册独立构建目标，源文件路径相对于该配置文件所在目录。各个示例共用[构建函数](../cmake/BIMBaseManaged.cmake)和[框架及引用配置](../examples/Directory.Build.props)。具体步骤见[新增测试插件](../README.md#新增测试插件)。

按任务范围分别处理构建、部署和注册。

- **构建**　按 [README](../README.md#手动构建) 构建 net48 x64 版。示例 DLL 自带命令入口。
- **部署**　按[部署说明](../README.md#部署底层-dll)配套更新 Native 和 Interop，核对目标宿主和 ABI 版本。
- **注册**　用 [New-BIMBasePlugin.ps1](../scripts/New-BIMBasePlugin.ps1) 按插件名生成 `.plugin`，同步至示例子目录和 BIMBase 的 `c#plugin` 注册目录。默认引用 CMake 构建的同名 DLL。命令入口位于外部工程时，通过 `-EntryAssembly` 指定实际入口 DLL。参见[配置生成示例](../README.md#生成并同步插件配置)。

### 6.2. 对照验证

先固定原示例的参数、模型和操作顺序。需要宿主验证时，在工程副本上用等价输入核对创建数量、业务对象类型、端点或弧向、楼层、截面、材料、业务键和撤销粒度。另测无效输入、取消、失败恢复和提交后失效。区分静态核对、编译链接、BIMBase 实测及双宿主对照，分别记录证据。

| 插件及版本 | Revit 成员或工作流 | BIMBase 实现及限制 | 验证结果 | 证据 |
| --- | --- | --- | --- | --- |
| [CreateBeamsColumnsBraces · C# · SDK 2027.3](../docs/CreateBeamsColumnsBraces.md) | 标高与族类型枚举、Revit 点式和曲线放置、五个内置参数、提交与回滚 | 梁和支撑调用 `NewFamilyInstance(Curve, FamilySymbol, Level, StructuralType)`，点式柱使用 `NewColumn`。支持自带入口、连续楼层、矩形及项目截面、指定材料、框架重建和批量管理支撑 | 原记录已核对曲线接口声明与 KIT 导入符号。架构拆分后仅静态检查，待编译及宿主验证 | [源码映射及预期结果](../docs/CreateBeamsColumnsBraces.md) · [构建与调用](../README.md) |

后续候选示例包括 `FrameBuilder`、`Truss`、`FoundationSlab`、`NewOpenings`、`ShaftHolePuncher`、`CreateDimensions` 和 `TagBeam`。

### 6.3. 兼容边界

| 范围 | 实施与验证重点 |
| --- | --- |
| 基础数据、单位、构件查询 | 优先覆盖已映射的类型、内置参数和常见几何。对元素 ID、实例与类型归属、数值单位、空值、枚举与可见性分别验证 |
| 原生建模与事务 | 按支持的构件和创建重载实施。分别验证撤销粒度、子事务、再生、失败处理以及事件发生时机 |
| 族、稳定几何引用、链接与视图 | 按目标用例评估族型、宿主约束和几何对应关系。跨平台稳定引用和视图结果需要独立证据 |
| RVT/RFA 与协同服务 | 将原生文件读写、任意族公式与约束求解、中心模型同步及云服务列为宿主能力依赖，按对应平台能力评估 |

扩展兼容范围时，记录目标重载、对应 KIT 对象、支持与拒绝的输入、宿主及程序集版本、复现步骤、实际结果和未验证项。手工用例与预期值可参照 [CreateBeamsColumnsBraces](../docs/CreateBeamsColumnsBraces.md#手工对照用例)。
