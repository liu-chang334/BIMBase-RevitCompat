using System;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.Creation;

/// <summary>通过 DB.Document.Create 访问的创建入口。构件先暂存，提交所属事务时才写入工程。</summary>
public sealed class Document
{
    /// <summary>提供会话、选型目录和参数校验的工程文档。</summary>
    private readonly DB.Document _document;

    /// <summary>将创建入口绑定到已有文档，复用其事务。</summary>
    /// <param name="document">本次建模操作所属的工程文档。</param>
    internal Document(DB.Document document) => _document = document;

    /// <summary>按工程绝对坐标暂存直梁、水平圆弧梁或直线支撑。</summary>
    /// <param name="curve">有界轴线，坐标单位为英尺。支撑仅支持直线。</param>
    /// <param name="symbol">本事务的结构框架类型，可使用临时矩形类型。</param>
    /// <param name="level">参考标高。梁优先归入下层，支撑可传层底或层顶，端点高程保持不变。</param>
    /// <param name="structuralType">指定梁（Beam）或支撑（Brace）。点式柱使用 NewColumn。</param>
    /// <returns>带临时 ID 的实例快照。提交成功后可据此查询工程业务键。</returns>
    /// <exception cref="ArgumentNullException">曲线、族类型或标高为空。</exception>
    /// <exception cref="ArgumentException">族类型或标高未在当前文档登记，或类型不可用于框架。</exception>
    /// <exception cref="ArgumentOutOfRangeException">结构用途超出梁和支撑的范围。</exception>
    /// <exception cref="NotSupportedException">曲线与结构用途的组合不受支持，例如用圆弧创建支撑。</exception>
    public FamilyInstance NewFamilyInstance(Curve curve, FamilySymbol symbol, Level level, StructuralType structuralType)
    {
        // 写入回调通过 out 取得临时 ID，成功后再构造托管实例快照。
        long instance = 0;
        _document.Transaction.Write(session =>
        {
            if (curve is null)
                throw new ArgumentNullException(nameof(curve));
            _document.ValidateFramingPlacement(symbol, level);
            if (structuralType is not (StructuralType.Beam or StructuralType.Brace))
                throw new ArgumentOutOfRangeException(nameof(structuralType), "曲线放置只支持梁和支撑。");

            // 端点使用原始英尺坐标，圆弧另传弧上点，由原生层统一换算并拟合。
            var axis = new NativeMethods.CurveData { Start = curve.Start, End = curve.End };
            switch (curve)
            {
                case Line:
                    axis.Kind = NativeMethods.CurveKind.Line;
                    break;
                case Arc arc when structuralType == StructuralType.Beam:
                    axis.Kind = NativeMethods.CurveKind.Arc;
                    axis.PointOnArc = arc.PointOnArc;
                    break;
                default:
                    throw new NotSupportedException("梁支持直线和水平圆弧，支撑仅支持直线。");
            }
            return NativeMethods.NewFamilyInstance(session, ref axis, symbol.Id, level.Id, structuralType, out instance);
        });
        return new FamilyInstance(instance, curve, symbol, level, structuralType);
    }

    /// <summary>按平面点暂存柱，提交前需补齐柱底和柱顶的标高约束。</summary>
    /// <param name="point">柱的平面放置点，单位为英尺，Z 坐标应为 0。</param>
    /// <param name="familySymbolId">当前会话中结构柱类别的类型 ID。</param>
    /// <param name="level">初始标高 ID，用于初始化柱底和柱顶约束。</param>
    /// <returns>可用于设置标高、偏移及材料的临时实例 ID。</returns>
    public long NewColumn(Point3 point, long familySymbolId, long level)
    {
        // 后续设置柱底、柱顶和偏移时，都使用这里返回的临时 ID。
        long instance = 0;
        _document.Transaction.Write(session => NativeMethods.NewColumn(session, point, familySymbolId, level, out instance));
        return instance;
    }

    /// <summary>通过端点接口暂存直梁或直线支撑。端点高程不叠加标高。</summary>
    /// <param name="start">轴线起点的工程绝对坐标，单位为英尺。</param>
    /// <param name="end">轴线终点的工程绝对坐标，单位为英尺。</param>
    /// <param name="familySymbolId">当前会话中结构框架类别的类型 ID。</param>
    /// <param name="level">梁传层顶标高 ID。支撑传层底标高 ID，并另设 ReferenceLevel。</param>
    /// <param name="kind">构件种类，仅接受 Beam 或 Brace。</param>
    /// <returns>本次暂存的梁或支撑的临时实例 ID。</returns>
    public long NewFraming(Point3 start, Point3 end, long familySymbolId, long level, StructuralKind kind)
    {
        // 端点接口直接返回原生层分配的临时 ID。
        long instance = 0;
        _document.Transaction.Write(session =>
            NativeMethods.NewFraming(session, start, end, familySymbolId, level, kind, out instance));
        return instance;
    }

    /// <summary>按类别和尺寸复用或声明临时矩形类型，提交使用它的构件时才解析实际截面。</summary>
    /// <param name="category">结构柱或结构框架类别。</param>
    /// <param name="widthMm">矩形截面宽度，单位为毫米，须为正整数。</param>
    /// <param name="heightMm">矩形截面高度，单位为毫米，须为正整数。</param>
    /// <returns>可直接用于本事务选型的临时类型快照，截面业务键为默认值。</returns>
    public FamilySymbol RectangularFamilySymbol(StructuralCategory category, int widthMm, int heightMm)
    {
        // 先接收原生目录条目，再由文档复制名称并登记类型。
        NativeMethods.FamilySymbol familySymbol = default;
        _document.Transaction.Write(session =>
            NativeMethods.RectangularFamilySymbol(session, category, widthMm, heightMm, out familySymbol));
        return _document.CopyFamilySymbol(familySymbol);
    }
}
