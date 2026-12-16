using System;
using System.Runtime.InteropServices;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.Interop;

/// <remarks>创建接口接收会话内的类型和标高标识，将新构件暂存到当前事务。</remarks>
internal static partial class NativeMethods
{
    /// <summary>曲线在 C ABI 中的类型标记，决定是否读取弧上点。</summary>
    internal enum CurveKind : int
    {
        /// <summary>有界直线段，对应 BR_LINE。</summary>
        Line = 1,

        /// <summary>由三个点描述的圆弧，对应 BR_ARC。</summary>
        Arc = 2
    }

    /// <summary>对应 BR_Curve 的有向定位轴线，使用工程绝对坐标，单位为英尺。</summary>
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct CurveData
    {
        /// <summary>轴线类型，决定原生层采用直线定位还是圆弧拟合。</summary>
        internal CurveKind Kind;

        /// <summary><c>Start</c> 为起点，<c>End</c> 为终点，<c>PointOnArc</c> 为弧上内点，直线忽略该点。</summary>
        internal Point3 Start, End, PointOnArc;

        /// <summary>构件定位和轴网创建共用的有向曲线表示，保留原始英尺坐标和弧上点。</summary>
        internal CurveData(Curve curve)
        {
            Start = curve.Start;
            End = curve.End;
            switch (curve)
            {
                case Line:
                    Kind = CurveKind.Line;
                    PointOnArc = default;
                    break;
                case Arc arc:
                    Kind = CurveKind.Arc;
                    PointOnArc = arc.PointOnArc;
                    break;
                default:
                    throw new NotSupportedException("定位曲线只支持直线和圆弧。");
            }
        }
    }

    /// <summary>按类别和尺寸取得或登记临时矩形类型。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="category">结构柱或结构框架的截面类别。</param>
    /// <param name="widthMm">矩形截面宽度，单位为毫米，须为正整数。</param>
    /// <param name="heightMm">矩形截面高度，单位为毫米，须为正整数。</param>
    /// <param name="familySymbol">输出可用于本次事务选型的类型，暂不分配截面业务键。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_rectangular_symbol")]
    internal static partial int RectangularFamilySymbol(ulong session, StructuralCategory category,
                                                        int widthMm, int heightMm, out FamilySymbol familySymbol);

    /// <summary>暂存一根结构柱，提交前需设置相邻的柱底、柱顶标高。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="point">柱的放置点，单位为英尺，Z 坐标应为 0。</param>
    /// <param name="familySymbolId">本会话的结构柱类型 ID。</param>
    /// <param name="level">柱的初始标高 ID。</param>
    /// <param name="instance">成功时输出临时实例 ID，供设置参数及提交后查询业务键。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_new_column")]
    internal static partial int NewColumn(ulong session, Point3 point, long familySymbolId, long level, out long instance);

    /// <summary>按点暂存竖直柱，由原生目录推导本层层顶。</summary>
    /// <param name="session">当前可写会话，要求 ABI v6。</param>
    /// <param name="location">按值传递的插入点，单位为英尺。</param>
    /// <param name="familySymbolId">本会话的柱类型 ID。</param>
    /// <param name="level">初始参考标高 ID。</param>
    /// <param name="structuralType">仅限 StructuralType.Column。</param>
    /// <param name="instance">成功时输出临时实例 ID。</param>
    /// <returns>原生状态码，非零时由事务读取诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_new_family_instance_at_point")]
    internal static partial int NewFamilyInstanceAtPoint(ulong session, Point3 location, long familySymbolId, long level,
                                                         StructuralType structuralType, out long instance);

    /// <summary>使用两个绝对坐标端点暂存直梁或直线支撑。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="start">起点工程坐标，单位为英尺。</param>
    /// <param name="end">终点工程坐标，单位为英尺。</param>
    /// <param name="familySymbolId">当前会话的结构框架类型 ID。</param>
    /// <param name="level">梁用层顶标高 ID，支撑用层底标高 ID 并另设参考标高。</param>
    /// <param name="kind">原生构件种类，仅支持梁或支撑。</param>
    /// <param name="instance">成功时输出临时实例 ID，供设置参数及提交后查询业务键。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_new_framing")]
    internal static partial int NewFraming(ulong session, Point3 start, Point3 end, long familySymbolId, long level,
                                           StructuralKind kind, out long instance);

    /// <summary>按有界曲线暂存梁或支撑，原生层根据参考标高选择相邻楼层。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="curve">只读输入的轴线数据，按引用传递，坐标单位为英尺。</param>
    /// <param name="familySymbolId">当前会话的结构框架类型 ID。</param>
    /// <param name="level">当前会话的参考标高 ID，端点高程不会叠加该标高。</param>
    /// <param name="structuralType">结构用途，梁可用直线或水平圆弧，支撑仅可用直线。</param>
    /// <param name="instance">成功时输出临时实例 ID，供设置参数及提交后查询业务键。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_new_family_instance")]
    internal static partial int NewFamilyInstance(ulong session, ref CurveData curve, long familySymbolId, long level,
                                                  StructuralType structuralType, out long instance);
}
