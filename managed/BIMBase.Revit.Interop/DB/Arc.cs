using System;

namespace BIMBase.Structure.DB;

/// <summary>由两个端点和弧上另一点确定的圆弧。</summary>
public sealed class Arc : Curve
{
    private Arc(Point3 end0, Point3 end1, Point3 pointOnArc) : base(end0, end1)
    {
        CheckPoint(pointOnArc, nameof(pointOnArc));
        if (pointOnArc == end0 || pointOnArc == end1)
            throw new ArgumentException("弧上点不能与端点重合。", nameof(pointOnArc));
        PointOnArc = pointOnArc;
    }

    /// <summary>指定从 Start 到 End 的走向，可取弧上任意内点。</summary>
    public Point3 PointOnArc { get; }

    public static Arc Create(Point3 end0, Point3 end1, Point3 pointOnArc) => new(end0, end1, pointOnArc);

    /// <summary>按圆心、半径（英尺）、起止角（弧度）和两个正交单位向量生成有界圆弧。</summary>
    public static Arc Create(Point3 center, double radius, double startAngle, double endAngle, Point3 xAxis, Point3 yAxis)
    {
        if (!(radius > 0 && radius <= 30000))
            throw new ArgumentOutOfRangeException(nameof(radius), "圆弧半径须大于 0 且不超过 30000 英尺。");
        double sweep = endAngle - startAngle;
        if (!(sweep > 0 && sweep < 2 * Math.PI))
            throw new ArgumentOutOfRangeException(nameof(endAngle), "有界圆弧的扫角须大于 0 且小于一整周。");

        static double Dot(Point3 a, Point3 b) => a.X * b.X + a.Y * b.Y + a.Z * b.Z;
        const double epsilon = 1e-9;
        if (!(Math.Abs(Dot(xAxis, xAxis) - 1) <= epsilon && Math.Abs(Dot(yAxis, yAxis) - 1) <= epsilon &&
              Math.Abs(Dot(xAxis, yAxis)) <= epsilon))
            throw new ArgumentException("圆弧的两个坐标轴必须是相互垂直的单位向量。");

        Point3 At(double angle)
        {
            double x = radius * Math.Cos(angle), y = radius * Math.Sin(angle);
            return new Point3(center.X + x * xAxis.X + y * yAxis.X, center.Y + x * xAxis.Y + y * yAxis.Y,
                              center.Z + x * xAxis.Z + y * yAxis.Z);
        }
        return Create(At(startAngle), At(endAngle), At(startAngle + sweep / 2));
    }
}
