namespace BIMBase.Structure.DB;

/// <summary>由两个端点确定的直线段。</summary>
public sealed class Line : Curve
{
    private Line(Point3 start, Point3 end) : base(start, end) { }

    public static Line CreateBound(Point3 endpoint1, Point3 endpoint2) => new(endpoint1, endpoint2);
}
