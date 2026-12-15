namespace BIMBase.Structure.DB.Structure;

/// <summary>端点放置接口使用的原生构件种类，数值与 BR_BEAM、BR_BRACE、BR_COLUMN 对应。</summary>
public enum StructuralKind : int
{
    /// <summary>直梁，放置时传入层顶标高。</summary>
    Beam = 1,

    /// <summary>直线支撑，放置后需另设参考标高。</summary>
    Brace = 2,

    /// <summary>结构柱，使用 NewColumn 单独放置。</summary>
    Column = 3
}
