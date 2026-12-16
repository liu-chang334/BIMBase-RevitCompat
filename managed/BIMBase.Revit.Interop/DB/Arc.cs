using System;

namespace BIMBase.Structure.DB;

/// <summary>由两个端点和弧上内点表示的有向圆弧。建梁时由原生层拟合并校验水平圆弧。</summary>
public sealed class Arc : Curve
{
    /// <summary>校验三点的坐标及重合情况，保留调用方指定的弧上点。</summary>
    /// <param name="end0">起点的工程绝对坐标，单位为英尺。</param>
    /// <param name="end1">终点的工程绝对坐标，单位为英尺。</param>
    /// <param name="pointOnArc">用于确定弧段走向的弧上内点，单位为英尺。</param>
    private Arc(Point3 end0, Point3 end1, Point3 pointOnArc) : base(end0, end1)
    {
        pointOnArc.CheckFinite(nameof(pointOnArc));
        if (pointOnArc == end0 || pointOnArc == end1)
            throw new ArgumentException("弧上点不能与端点重合。", nameof(pointOnArc));
        PointOnArc = pointOnArc;
    }

    /// <summary>起点与终点之间的弧上点，可偏离弧长中点。</summary>
    public Point3 PointOnArc { get; }

    /// <summary>按起点、终点和弧上点构造用于放置的圆弧。</summary>
    /// <param name="end0">起点的工程绝对坐标，单位为英尺。</param>
    /// <param name="end1">终点的工程绝对坐标，单位为英尺。</param>
    /// <param name="pointOnArc">用于确定弧段走向的弧上内点，单位为英尺。</param>
    /// <returns>从起点经过指定弧上点到达终点的圆弧描述。</returns>
    /// <exception cref="ArgumentException">三个点中有重合点或坐标包含非有限值。</exception>
    public static Arc Create(Point3 end0, Point3 end1, Point3 pointOnArc) => new(end0, end1, pointOnArc);

    /// <summary>按圆心、半径、角度范围和局部坐标轴构造有界圆弧。</summary>
    /// <param name="center">圆心的工程绝对坐标，单位为英尺。</param>
    /// <param name="radius">圆弧半径，单位为英尺，须大于 0 且不超过 30000。</param>
    /// <param name="startAngle">从局部 X 轴起算的起始角，单位为弧度。</param>
    /// <param name="endAngle">终止角，单位为弧度。与起始角之差须大于 0 且小于 2π。</param>
    /// <param name="xAxis">圆弧所在平面的局部 X 轴单位向量。</param>
    /// <param name="yAxis">与局部 X 轴垂直的单位向量，确定角度增大的方向。</param>
    /// <returns>由两个端点和半扫角处的弧上点表示的圆弧。</returns>
    /// <exception cref="ArgumentOutOfRangeException">半径或扫角超出允许范围。</exception>
    /// <exception cref="ArgumentException">坐标轴不满足正交单位向量要求，或计算所得的点无效。</exception>
    public static Arc Create(Point3 center, double radius, double startAngle, double endAngle, Point3 xAxis, Point3 yAxis)
    {
        if (!(radius > 0 && radius <= 30000))
            throw new ArgumentOutOfRangeException(nameof(radius), "圆弧半径须大于 0 且不超过 30000 英尺。");
        // 扫角必须小于一整周，才能用两个不同的端点表示。
        double sweep = endAngle - startAngle;
        if (!(sweep > 0 && sweep < 2 * Math.PI))
            throw new ArgumentOutOfRangeException(nameof(endAngle), "有界圆弧的扫角须大于 0 且小于一整周。");

        // 点积用于检查向量 a、b 的长度和正交性。
        static double Dot(Point3 a, Point3 b) => a.X * b.X + a.Y * b.Y + a.Z * b.Z;
        // 允许单位长度平方和正交点积存在微小的浮点误差。
        const double epsilon = 1e-9;
        if (!(Math.Abs(Dot(xAxis, xAxis) - 1) <= epsilon && Math.Abs(Dot(yAxis, yAxis) - 1) <= epsilon &&
              Math.Abs(Dot(xAxis, yAxis)) <= epsilon))
            throw new ArgumentException("圆弧的两个坐标轴必须是相互垂直的单位向量。");

        // 将弧度角 angle 对应的局部圆周点转换为工程坐标。
        Point3 At(double angle)
        {
            // x、y 分别为沿两条局部坐标轴的有符号距离，单位为英尺。
            double x = radius * Math.Cos(angle), y = radius * Math.Sin(angle);
            return new Point3(center.X + x * xAxis.X + y * yAxis.X, center.Y + x * xAxis.Y + y * yAxis.Y,
                              center.Z + x * xAxis.Z + y * yAxis.Z);
        }
        return Create(At(startAngle), At(endAngle), At(startAngle + sweep / 2));
    }
}
