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
        start.CheckFinite(nameof(start));
        end.CheckFinite(nameof(end));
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
}
