namespace BIMBase.Structure.DB.Structure;

/// <summary>对应 Revit 2027 的结构用途。当前曲线放置重载只接受 Beam 和 Brace。</summary>
public enum StructuralType : int
{
    /// <summary>非结构构件。</summary>
    NonStructural = 0,

    /// <summary>结构梁，支持直线或水平圆弧轴线。</summary>
    Beam = 1,

    /// <summary>结构支撑，当前仅支持直线轴线。</summary>
    Brace = 2,

    /// <summary>竖直结构柱，使用 NewFamilyInstance 的 Point3 重载。</summary>
    Column = 3,

    /// <summary>结构基础，保留对应的 Revit 枚举值。</summary>
    Footing = 4,

    /// <summary>尚未确定具体用途的结构框架构件。</summary>
    UnknownFraming = 5
}
