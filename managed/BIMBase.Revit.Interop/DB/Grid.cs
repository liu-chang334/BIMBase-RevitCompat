using System;
using System.Runtime.InteropServices;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <summary>工程中的一根直线或圆弧轴线。多根轴线可在同一事务内依次创建。</summary>
/// <remarks>提交前访问暂存数据，提交后可在原会话内读取经复核的轴线。回滚或释放事务后该对象失效。</remarks>
public class Grid : DatumPlane
{
    private Grid(Document document, long id) : base(document, id) { }

    /// <summary>按水平有界直线暂存一根轴线，提交事务时写入工程。</summary>
    /// <param name="document">由当前 BIMBase 主线程事务提供的工程文档。</param>
    /// <param name="line">有向直线段，两端点为工程绝对坐标，单位为英尺。</param>
    /// <returns>自动分配轴号的轴线，提交前可通过 <see cref="Name"/> 修改轴号。</returns>
    /// <exception cref="ArgumentNullException">文档或直线为空。</exception>
    /// <exception cref="ArgumentException">直线两端的高程差超过水平容差。</exception>
    /// <exception cref="ObjectDisposedException">文档所属事务已释放。</exception>
    /// <exception cref="InvalidOperationException">调用线程不符、事务已有写入失败或原生标识无效。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">直线过短、坐标换算溢出、工程切换或会话不可写。</exception>
    public static Grid Create(Document document, Line line) => CreateCore(document, line, nameof(line));

    /// <summary>按水平有界圆弧暂存一根轴线，提交事务时写入工程。</summary>
    /// <param name="document">由当前 BIMBase 主线程事务提供的工程文档。</param>
    /// <param name="arc">起点、终点和弧上点在同一水平面内的圆弧，坐标单位为英尺。</param>
    /// <returns>自动分配轴号的弧形轴线，提交前可通过 <see cref="Name"/> 修改轴号。</returns>
    /// <exception cref="ArgumentNullException">文档或圆弧为空。</exception>
    /// <exception cref="ArgumentException">终点或弧上点与起点的高程差超过水平容差。</exception>
    /// <exception cref="ObjectDisposedException">文档所属事务已释放。</exception>
    /// <exception cref="InvalidOperationException">调用线程不符、事务已有写入失败或原生标识无效。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">圆弧退化、拟合失败、工程切换或会话不可写。</exception>
    public static Grid Create(Document document, Arc arc) => CreateCore(document, arc, nameof(arc));

    /// <summary>获取或修改当前轴线的主轴号。仅在提交前允许改名。</summary>
    /// <value>自动分配或显式设置的轴号，不含 BIMBase 的分号和分区。</value>
    /// <exception cref="ArgumentNullException">新轴号为空引用。</exception>
    /// <exception cref="ArgumentException">轴号为空白、含控制字符或 UTF-16 编码无效。</exception>
    /// <exception cref="ObjectDisposedException">所属事务已释放。</exception>
    /// <exception cref="InvalidOperationException">调用线程不符、写入已中止或原生返回的数据无效。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">轴号重复、轴线失效或会话不允许该操作。</exception>
    public override string Name
    {
        get
        {
            Read(out var name);
            // 原生名称只借用到下一次调用，此处立即复制。
            return Marshal.PtrToStringUni(name) ?? throw new InvalidOperationException("未能读取原生轴号。");
        }
        set => Document.Transaction.Write(session =>
        {
            ValidateName(value);
            return NativeMethods.SetGridName(session, Id, value);
        });
    }

    /// <summary>获取轴线的有向模型基线，坐标为工程绝对坐标，单位为英尺。</summary>
    /// <value>独立的 <see cref="Line"/> 或 <see cref="Arc"/>。圆弧用弧长中点表示弧段走向。</value>
    /// <exception cref="ObjectDisposedException">所属事务已释放。</exception>
    /// <exception cref="InvalidOperationException">调用线程不符或原生曲线类型无效。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">工程切换、轴线失效或读取失败。</exception>
    public Curve Curve
    {
        get
        {
            var data = Read(out _);
            return data.Kind == NativeMethods.CurveKind.Arc
                ? Arc.Create(data.Start, data.End, data.PointOnArc)
                : Line.CreateBound(data.Start, data.End);
        }
    }

    /// <summary>判断当前轴线的模型基线是否为圆弧。</summary>
    /// <value>圆弧返回 <see langword="true"/>，直线返回 <see langword="false"/>。</value>
    /// <exception cref="ObjectDisposedException">所属事务已释放。</exception>
    /// <exception cref="InvalidOperationException">调用线程不符或原生曲线类型无效。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">工程切换、轴线失效或读取失败。</exception>
    public bool IsCurved => Read(out _).Kind == NativeMethods.CurveKind.Arc;

    /// <summary>两种重载共用写入路径，参数错误也要计入事务的首次写入失败。</summary>
    private static Grid CreateCore(Document document, Curve curve, string parameterName)
    {
        if (document is null)
            throw new ArgumentNullException(nameof(document));

        Grid? created = null;
        document.Transaction.Write(session =>
        {
            if (curve is null)
                throw new ArgumentNullException(parameterName);
            // 按原生 kGeometryToleranceMm 的 0.01 毫米容差检查高差。坐标换算与拟合留给原生层。
            const double toleranceFeet = 0.01 / 304.8;
            if (Math.Abs(curve.End.Z - curve.Start.Z) > toleranceFeet ||
                (curve is Arc arc && Math.Abs(arc.PointOnArc.Z - curve.Start.Z) > toleranceFeet))
                throw new ArgumentException("轴线必须位于水平面内。", parameterName);

            var data = new NativeMethods.CurveData(curve);
            int status = NativeMethods.CreateGrid(session, ref data, out long id);
            if (status == NativeMethods.Ok)
            {
                if (id <= 0)
                    throw new InvalidOperationException("原生轴线标识无效。");
                created = new Grid(document, id);
            }
            return status;
        });
        return created!;
    }

    /// <summary>通过创建时的会话读取，避免在工程切换、回滚或撤销后返回过期缓存。</summary>
    private NativeMethods.CurveData Read(out IntPtr name)
    {
        NativeMethods.Check(NativeMethods.GetGrid(Document.Transaction.Session, Id, out var data, out name));
        if (data.Kind is not (NativeMethods.CurveKind.Line or NativeMethods.CurveKind.Arc))
            throw new InvalidOperationException("未知的原生轴线类型。");
        return data;
    }

    /// <summary>拒绝会导致原生字符串截断的空字符、其他控制字符及未配对的 UTF-16 代理项。</summary>
    private static void ValidateName(string value)
    {
        if (value is null)
            throw new ArgumentNullException(nameof(value));
        if (string.IsNullOrWhiteSpace(value))
            throw new ArgumentException("轴号不能为空或全为空白。", nameof(value));
        for (int i = 0; i < value.Length; ++i)
        {
            if (char.IsControl(value[i]))
                throw new ArgumentException("轴号不能包含控制字符。", nameof(value));
            if (!char.IsSurrogate(value[i]))
                continue;
            if (!char.IsSurrogatePair(value, i))
                throw new ArgumentException("轴号包含无效的 UTF-16 字符。", nameof(value));
            ++i;
        }
    }
}
