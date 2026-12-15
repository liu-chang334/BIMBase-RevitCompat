using System;

namespace BIMBase.Structure.DB;

/// <summary>有界定位曲线，点坐标均为工程绝对坐标，单位为英尺。</summary>
public abstract class Curve
{
    internal Curve(Point3 start, Point3 end)
    {
        CheckPoint(start, nameof(start));
        CheckPoint(end, nameof(end));
        if (start == end)
            throw new ArgumentException("定位曲线的两个端点不能重合。");
        Start = start;
        End = end;
    }

    public Point3 Start { get; }
    public Point3 End { get; }
    public Point3 GetEndPoint(int index) => index switch
    {
        0 => Start,
        1 => End,
        _ => throw new ArgumentOutOfRangeException(nameof(index))
    };

    private protected static void CheckPoint(Point3 point, string name)
    {
        static bool Finite(double x) => !double.IsNaN(x) && !double.IsInfinity(x);
        if (!Finite(point.X) || !Finite(point.Y) || !Finite(point.Z))
            throw new ArgumentException("坐标必须是有限值。", name);
    }
}
