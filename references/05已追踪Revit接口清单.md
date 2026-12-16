# 已追踪 Revit 接口清单

- [1. 创建族实例](#1-创建族实例)
  - [1.1. Autodesk.Revit.Creation.Document.NewFamilyInstance](#11-autodeskrevitcreationdocumentnewfamilyinstance)
  - [1.2. Autodesk.Revit.Creation.ItemFactoryBase.NewFamilyInstance](#12-autodeskrevitcreationitemfactorybasenewfamilyinstance)
- [2. 几何方法](#2-几何方法)
  - [2.1. Autodesk.Revit.DB.Line.CreateBound](#21-autodeskrevitdblinecreatebound)
  - [2.2. Autodesk.Revit.DB.Arc.Create（三点）](#22-autodeskrevitdbarccreate三点)
  - [2.3. Autodesk.Revit.DB.Arc.Create（圆心、半径和角度）](#23-autodeskrevitdbarccreate圆心半径和角度)
  - [2.4. Autodesk.Revit.DB.Curve.GetEndPoint](#24-autodeskrevitdbcurvegetendpoint)
- [3. 事务方法](#3-事务方法)
- [4. 标高相关](#4-标高相关)
  - [4.1. Autodesk.Revit.DB.Level.Create](#41-autodeskrevitdblevelcreate)
- [5. 轴网相关](#5-轴网相关)
  - [5.1. Autodesk.Revit.DB.Grid.Create（直线）](#51-autodeskrevitdbgridcreate直线)
  - [5.2. Autodesk.Revit.DB.Grid.Create（圆弧）](#52-autodeskrevitdbgridcreate圆弧)

按 Revit 2027.3 的声明类型和重载登记本仓库已有的 C# 公开方法。签名以 Revit 为准，写全返回类型、声明类型、方法名、形参类型和名称。点击对应的 BIMBase 入口可查看实际声明。

**已实现**表示仓库已有对应重载，支持范围见各条说明。**已适配**表示已有对应操作，但类型、调用方式或返回值存在差异。登记依据为源码及 SDK 静态核对，宿主验证情况见 [04 设计记录](04Revit与BIMBase结构建模对比及封装设计记录.md#62-对照验证)。仅有候选方案的重载保留在 [03 接口封装清单](03BIMBase结构模块-Revit2027接口封装清单.md)。

## 1. 创建族实例

### 1.1. Autodesk.Revit.Creation.Document.NewFamilyInstance

```text
public Autodesk.Revit.DB.FamilyInstance Autodesk.Revit.Creation.Document.NewFamilyInstance(
    Autodesk.Revit.DB.Curve curve,
    Autodesk.Revit.DB.FamilySymbol symbol,
    Autodesk.Revit.DB.Level level,
    Autodesk.Revit.DB.Structure.StructuralType structuralType
)
```

**已实现** · [BIMBase.Structure.Creation.Document.NewFamilyInstance](../managed/BIMBase.Revit.Interop/Creation/Document.cs#L25)

通过 `tx.Document.Create.NewFamilyInstance(curve, symbol, level, structuralType)` 调用。当前支持直梁、水平圆弧梁和直线支撑。详见 [曲线放置限制](04Revit与BIMBase结构建模对比及封装设计记录.md#23-梁轴线与构件创建)。

### 1.2. Autodesk.Revit.Creation.ItemFactoryBase.NewFamilyInstance

```text
public Autodesk.Revit.DB.FamilyInstance Autodesk.Revit.Creation.ItemFactoryBase.NewFamilyInstance(
    Autodesk.Revit.DB.XYZ location,
    Autodesk.Revit.DB.FamilySymbol symbol,
    Autodesk.Revit.DB.Level level,
    Autodesk.Revit.DB.Structure.StructuralType structuralType
)
```

**已适配** · [BIMBase.Structure.Creation.ItemFactoryBase.NewFamilyInstance](../managed/BIMBase.Revit.Interop/Creation/ItemFactoryBase.cs#L34)

通过 `tx.Document.Create.NewFamilyInstance(location, symbol, level, StructuralType.Column)` 调用。以 `Point3` 代替 `XYZ`，仅支持竖直结构柱。传层底可直接提交，传独立层顶须补齐相邻底顶约束。实例的 `Location` 为原始插入点，`Curve` 为空。详见 [点式柱规则](04Revit与BIMBase结构建模对比及封装设计记录.md#231-点式竖直结构柱) 和 [C# 用例](../tests/ApiTests/Creation/ItemFactoryBase/NewFamilyInstance.cs)。

## 2. 几何方法

以下方法均为**已适配**。仓库用 `BIMBase.Structure.DB.Point3` 表示 Revit 的 `Autodesk.Revit.DB.XYZ` 参数或返回值。

### 2.1. Autodesk.Revit.DB.Line.CreateBound

```text
public static Autodesk.Revit.DB.Line Autodesk.Revit.DB.Line.CreateBound(
    Autodesk.Revit.DB.XYZ endpoint1,
    Autodesk.Revit.DB.XYZ endpoint2
)
```

[BIMBase.Structure.DB.Line.CreateBound](../managed/BIMBase.Revit.Interop/DB/Line.cs#L16) 返回由两个端点确定的有界直线段。

### 2.2. Autodesk.Revit.DB.Arc.Create（三点）

```text
public static Autodesk.Revit.DB.Arc Autodesk.Revit.DB.Arc.Create(
    Autodesk.Revit.DB.XYZ end0,
    Autodesk.Revit.DB.XYZ end1,
    Autodesk.Revit.DB.XYZ pointOnArc
)
```

[BIMBase.Structure.DB.Arc.Create](../managed/BIMBase.Revit.Interop/DB/Arc.cs#L29) 保存两端点和弧上点。用于建梁时再拟合并校验水平圆弧。

### 2.3. Autodesk.Revit.DB.Arc.Create（圆心、半径和角度）

```text
public static Autodesk.Revit.DB.Arc Autodesk.Revit.DB.Arc.Create(
    Autodesk.Revit.DB.XYZ center,
    System.Double radius,
    System.Double startAngle,
    System.Double endAngle,
    Autodesk.Revit.DB.XYZ xAxis,
    Autodesk.Revit.DB.XYZ yAxis
)
```

[BIMBase.Structure.DB.Arc.Create](../managed/BIMBase.Revit.Interop/DB/Arc.cs#L41) 仅生成有界圆弧，要求扫角大于 0 且小于 2π，两个坐标轴为正交单位向量。

### 2.4. Autodesk.Revit.DB.Curve.GetEndPoint

```text
public Autodesk.Revit.DB.XYZ Autodesk.Revit.DB.Curve.GetEndPoint(System.Int32 index)
```

[BIMBase.Structure.DB.Curve.GetEndPoint](../managed/BIMBase.Revit.Interop/DB/Curve.cs#L32) 按索引 0 或 1 返回起点或终点。

## 3. 事务方法

以下方法均为**已适配**。Revit 返回 `TransactionStatus`，本仓库通过异常报告失败。

```text
public Autodesk.Revit.DB.TransactionStatus Autodesk.Revit.DB.Transaction.Start(System.String name)
public Autodesk.Revit.DB.TransactionStatus Autodesk.Revit.DB.Transaction.Commit()
public Autodesk.Revit.DB.TransactionStatus Autodesk.Revit.DB.Transaction.RollBack()
```

| BIMBase 入口 | 调用差异 |
| --- | --- |
| [BIMBase.Structure.DB.Transaction.Start](../managed/BIMBase.Revit.Interop/DB/Transaction.cs#L27) | 静态方法，返回绑定当前工程的 `Transaction`，调用方用 `using` 管理会话 |
| [BIMBase.Structure.DB.Transaction.Commit](../managed/BIMBase.Revit.Interop/DB/Transaction.cs#L94) | 返回 `void`，提交暂存操作 |
| [BIMBase.Structure.DB.Transaction.RollBack](../managed/BIMBase.Revit.Interop/DB/Transaction.cs#L98) | 返回 `void`，丢弃未提交的操作 |

## 4. 标高相关
### 4.1. Autodesk.Revit.DB.Level.Create
```text
public static Autodesk.Revit.DB.Level Autodesk.Revit.DB.Level.Create(
    Autodesk.Revit.DB.Document document,
    System.Double elevation
)
```

**已实现** · [BIMBase.Structure.DB.Level.Create](../managed/BIMBase.Revit.Interop/DB/Level.cs#L21)

按英尺绝对高程暂存统一标高，提交时创建 `BPLevelData`。同一事务内使用返回值，重新打开事务可从 `Document.Levels` 读取。与已有或暂存统一标高间距须大于 0.03 mm。独立标高不改变楼层表，结构构件只能引用与结构边界唯一匹配的标高。见 [04 §2.2.1](04Revit与BIMBase结构建模对比及封装设计记录.md#221-levelcreate-与统一标高)。

## 5. 轴网相关

### 5.1. Autodesk.Revit.DB.Grid.Create（直线）

```text
public static Autodesk.Revit.DB.Grid Autodesk.Revit.DB.Grid.Create(
    Autodesk.Revit.DB.Document document,
    Autodesk.Revit.DB.Line line
)
```

**已实现** · [BIMBase.Structure.DB.Grid.Create(Document, Line)](../managed/BIMBase.Revit.Interop/DB/Grid.cs#L22)

按英尺绝对坐标暂存一条有向水平直线。提交时写入工程默认轴网模型，每次调用产生一根独立轴线。

### 5.2. Autodesk.Revit.DB.Grid.Create（圆弧）

```text
public static Autodesk.Revit.DB.Grid Autodesk.Revit.DB.Grid.Create(
    Autodesk.Revit.DB.Document document,
    Autodesk.Revit.DB.Arc arc
)
```

**已实现** · [BIMBase.Structure.DB.Grid.Create(Document, Arc)](../managed/BIMBase.Revit.Interop/DB/Grid.cs#L33)

支持三点确定的水平有界圆弧。按弧段方向计算半程点，回读时检查两端和半程点。

两个重载返回的轴线都支持 [Element.Name](../managed/BIMBase.Revit.Interop/DB/Grid.cs#L42)、[Grid.Curve](../managed/BIMBase.Revit.Interop/DB/Grid.cs#L62) 和 [Grid.IsCurved](../managed/BIMBase.Revit.Interop/DB/Grid.cs#L78)。仅在提交前可设置主轴号，提交后可读至会话释放。详见 [04 §2.4.1](04Revit与BIMBase结构建模对比及封装设计记录.md#241-gridcreate-与单根轴线)。
