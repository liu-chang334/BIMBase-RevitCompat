namespace BIMBase.Structure.DB.Structure;

/// <summary>构件材料选项，枚举顺序与原生材料编号保持一致。</summary>
public enum StructuralMaterial
{
    /// <summary>沿用构件所属楼层的材料。</summary>
    FollowStorey = 0,

    /// <summary>强度等级为 C30 的混凝土。</summary>
    C30,

    /// <summary>强度等级为 C40 的混凝土。</summary>
    C40,

    /// <summary>强度等级为 C50 的混凝土。</summary>
    C50,

    /// <summary>牌号为 Q235 的钢材。</summary>
    Q235,

    /// <summary>牌号为 Q355 的钢材。</summary>
    Q355
}
