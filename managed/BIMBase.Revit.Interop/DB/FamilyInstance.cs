using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.DB;

/// <summary>点式或曲线放置时的族实例快照。提交后、会话关闭前可用临时 ID 查询工程业务键。</summary>
public sealed class FamilyInstance
{
    /// <summary>保存会话内的实例身份和创建时的选型，不持有原生指针。</summary>
    private FamilyInstance(long id, FamilySymbol symbol, Level level, StructuralType structuralType)
    {
        Id = id;
        Symbol = symbol;
        Level = level;
        StructuralType = structuralType;
    }

    /// <summary>记录柱的原始插入点，实际端点由提交时的标高和偏移决定。</summary>
    internal FamilyInstance(long id, Point3 location, FamilySymbol symbol, Level level, StructuralType structuralType)
        : this(id, symbol, level, structuralType) => Location = location;

    /// <summary>记录梁或支撑的原始定位轴线。</summary>
    internal FamilyInstance(long id, Curve curve, FamilySymbol symbol, Level level, StructuralType structuralType)
        : this(id, symbol, level, structuralType) => Curve = curve;

    /// <summary>暂存实例的会话 ID，可传给 <see cref="Document.GetInstanceKey"/> 查询业务键。</summary>
    public long Id { get; }

    /// <summary>点式柱创建时传入的插入点，单位为英尺。曲线放置时为 <see langword="null"/>。</summary>
    public Point3? Location { get; }

    /// <summary>创建时传入的有向轴线，单位为英尺。点式柱为 <see langword="null"/>。</summary>
    public Curve? Curve { get; }

    /// <summary>创建时选用的族类型快照，可供同一会话的多个实例复用。</summary>
    public FamilySymbol Symbol { get; }

    /// <summary>创建时传入的标高。后续调整柱端约束或支撑参考标高不会改变此快照。</summary>
    public Level Level { get; }

    /// <summary>创建时所选标高的会话 ID。</summary>
    public long LevelId => Level.Id;

    /// <summary>创建时指定的结构用途，区分柱、梁和支撑。</summary>
    public StructuralType StructuralType { get; }
}
