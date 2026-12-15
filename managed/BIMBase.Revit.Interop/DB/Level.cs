namespace BIMBase.Structure.DB;

/// <summary>当前事务的标高，绝对高程单位为英尺。可直接传入 Levels 或 Storeys 中的标高快照。</summary>
public sealed record Level(long Id, double Elevation)
{
    public static implicit operator Level(LevelInfo info) => new(info.Id, info.Elevation);
}
