using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.DB;

/// <summary>曲线放置时的族实例快照。提交后、会话关闭前可用临时 ID 查询工程业务键。</summary>
public sealed class FamilyInstance
{
    /// <summary>将原生层返回的临时 ID 与本次放置参数一起保存。</summary>
    /// <param name="id">当前事务分配的临时实例 ID。</param>
    /// <param name="curve">定位轴线，端点为工程绝对坐标。</param>
    /// <param name="symbol">放置使用的结构框架类型。</param>
    /// <param name="level">创建时选择的参考标高。</param>
    /// <param name="structuralType">实例用途，取梁或支撑。</param>
    internal FamilyInstance(long id, Curve curve, FamilySymbol symbol, Level level, StructuralType structuralType)
    {
        Id = id;
        Curve = curve;
        Symbol = symbol;
        Level = level;
        StructuralType = structuralType;
    }

    /// <summary>暂存实例的会话 ID，可传给 <see cref="Document.GetInstanceKey"/> 查询业务键。</summary>
    public long Id { get; }

    /// <summary>创建时传入的有向轴线，坐标单位为英尺。</summary>
    public Curve Curve { get; }

    /// <summary>创建时选用的族类型快照，可供同一会话的多个实例复用。</summary>
    public FamilySymbol Symbol { get; }

    /// <summary>创建时传入的标高。后续设置支撑参考标高不会改变此快照。</summary>
    public Level Level { get; }

    /// <summary>创建时所选标高的会话 ID。</summary>
    public long LevelId => Level.Id;

    /// <summary>创建时指定的结构用途，区分梁和支撑。</summary>
    public StructuralType StructuralType { get; }
}
