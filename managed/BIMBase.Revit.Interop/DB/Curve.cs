using System;

namespace BIMBase.Structure.DB;

/// <summary>有界定位曲线的基类，端点为工程绝对坐标，单位为英尺。</summary>
public abstract class Curve
{
    /// <summary>按给定方向保存两个有限且不重合的端点。</summary>
    /// <param name="start">曲线起点，索引为 0。</param>
    /// <param name="end">曲线终点，索引为 1。</param>
    /// <exception cref="ArgumentException">端点坐标含非有限值，或两端点重合。</exception>
    internal Curve(Point3 start, Point3 end)
    {
        CheckPoint(start, nameof(start));
        CheckPoint(end, nameof(end));
        if (start == end)
            throw new ArgumentException("定位曲线的两个端点不能重合。");
        Start = start;
        End = end;
    }

    /// <summary>曲线沿给定方向的起点。</summary>
    public Point3 Start { get; }

    /// <summary>曲线沿给定方向的终点。</summary>
    public Point3 End { get; }

    /// <summary>按索引读取有向曲线的端点。</summary>
    /// <param name="index">端点索引，0 表示起点，1 表示终点。</param>
    /// <returns>指定端点的工程绝对坐标，单位为英尺。</returns>
    /// <exception cref="ArgumentOutOfRangeException">索引超出 0 到 1 的范围。</exception>
    public Point3 GetEndPoint(int index) => index switch
    {
        0 => Start,
        1 => End,
        _ => throw new ArgumentOutOfRangeException(nameof(index))
    };

    /// <summary>检查点的三个坐标分量是否均为有限数值。</summary>
    /// <param name="point">待检查的三维点。</param>
    /// <param name="name">用于异常提示的原始参数名。</param>
    /// <exception cref="ArgumentException">任一分量为 NaN 或无穷大。</exception>
    private protected static void CheckPoint(Point3 point, string name)
    {
        // 逐个检查坐标分量 x，兼容缺少 double.IsFinite 的 net48。
        static bool Finite(double x) => !double.IsNaN(x) && !double.IsInfinity(x);
        if (!Finite(point.X) || !Finite(point.Y) || !Finite(point.Z))
            throw new ArgumentException("坐标必须是有限值。", name);
    }
}
