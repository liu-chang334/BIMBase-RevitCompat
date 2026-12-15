using System;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.Creation;

/// <summary>通过 DB.Document.Create 访问。所有创建操作暂存在所属文档的事务中。</summary>
public sealed class Document
{
    private readonly DB.Document _document;

    internal Document(DB.Document document) => _document = document;

    /// <summary>按绝对坐标暂存直梁、水平圆弧梁或直线支撑。提交成功后可用实例 Id 查询业务键。</summary>
    /// <param name="curve">以英尺为单位的有界轴线。支撑仅支持直线。</param>
    /// <param name="symbol">本事务中的结构框架类型，含 RectangularFamilySymbol 返回的临时类型。</param>
    /// <param name="level">参考标高。梁优先归属下层，支撑可传所属层的层底或层顶。不会重复叠加高程。</param>
    /// <param name="structuralType">Beam 或 Brace。点式柱使用 NewColumn。</param>
    public FamilyInstance NewFamilyInstance(Curve curve, FamilySymbol symbol, Level level, StructuralType structuralType)
    {
        long instance = 0;
        _document.Transaction.Write(session =>
        {
            if (curve is null)
                throw new ArgumentNullException(nameof(curve));
            _document.ValidateFramingPlacement(symbol, level);
            if (structuralType is not (StructuralType.Beam or StructuralType.Brace))
                throw new ArgumentOutOfRangeException(nameof(structuralType), "曲线放置只支持梁和支撑。");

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

    /// <summary>暂存柱，返回临时实例 ID。传入零 Z 放置点、柱类型 ID 和初始标高 ID，再设置底、顶标高。</summary>
    public long NewColumn(Point3 point, long familySymbolId, long level)
    {
        long instance = 0;
        _document.Transaction.Write(session => NativeMethods.NewColumn(session, point, familySymbolId, level, out instance));
        return instance;
    }

    /// <summary>暂存直梁或斜撑，返回临时实例 ID。端点为绝对坐标。梁传顶标高，斜撑传底标高并另设 ReferenceLevel。</summary>
    public long NewFraming(Point3 start, Point3 end, long familySymbolId, long level, StructuralKind kind)
    {
        long instance = 0;
        _document.Transaction.Write(session =>
            NativeMethods.NewFraming(session, start, end, familySymbolId, level, kind, out instance));
        return instance;
    }

    /// <summary>声明一个临时矩形类型，尺寸为整数毫米。仅当提交使用该类型的构件时才获取或创建实际截面。</summary>
    public FamilySymbol RectangularFamilySymbol(StructuralCategory category, int widthMm, int heightMm)
    {
        NativeMethods.FamilySymbol familySymbol = default;
        _document.Transaction.Write(session =>
            NativeMethods.RectangularFamilySymbol(session, category, widthMm, heightMm, out familySymbol));
        return _document.CopyFamilySymbol(familySymbol);
    }
}
