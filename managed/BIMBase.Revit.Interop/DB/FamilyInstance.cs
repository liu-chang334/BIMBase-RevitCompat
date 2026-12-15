using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.DB;

/// <summary>曲线放置时的实例快照。提交成功后、事务释放前，用 Document.GetInstanceKey(Id) 查询工程业务键。</summary>
public sealed class FamilyInstance
{
    internal FamilyInstance(long id, Curve curve, FamilySymbol symbol, Level level, StructuralType structuralType)
    {
        Id = id;
        Curve = curve;
        Symbol = symbol;
        Level = level;
        StructuralType = structuralType;
    }

    public long Id { get; }
    public Curve Curve { get; }
    public FamilySymbol Symbol { get; }
    /// <summary>创建时传入的标高。后续设置支撑参考标高不会改变此快照。</summary>
    public Level Level { get; }
    public long LevelId => Level.Id;
    public StructuralType StructuralType { get; }
}
