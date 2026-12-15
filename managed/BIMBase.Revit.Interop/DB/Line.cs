namespace BIMBase.Structure.DB;

/// <summary>由起点和终点确定的有向直线段。</summary>
public sealed class Line : Curve
{
    /// <summary>由曲线基类校验并保存两个端点。</summary>
    /// <param name="start">线段起点，单位为英尺。</param>
    /// <param name="end">与起点不同的终点，单位为英尺。</param>
    private Line(Point3 start, Point3 end) : base(start, end) { }

    /// <summary>按两点的传入顺序创建有界直线段。</summary>
    /// <param name="endpoint1">起点的工程绝对坐标，单位为英尺。</param>
    /// <param name="endpoint2">终点的工程绝对坐标，单位为英尺。</param>
    /// <returns>从第一个端点指向第二个端点的线段。</returns>
    /// <exception cref="System.ArgumentException">端点重合或坐标包含非有限值。</exception>
    public static Line CreateBound(Point3 endpoint1, Point3 endpoint2) => new(endpoint1, endpoint2);
}
