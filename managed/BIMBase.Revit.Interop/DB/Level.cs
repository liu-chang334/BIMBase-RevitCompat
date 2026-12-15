namespace BIMBase.Structure.DB;

/// <summary>供构件放置使用的标高，可从当前文档的标高或楼层快照转换得到。</summary>
/// <param name="Id">当前会话内的标高 ID。</param>
/// <param name="Elevation">标高的绝对高程，单位为英尺。</param>
public sealed record Level(long Id, double Elevation)
{
    /// <summary>将标高目录条目隐式转换为放置参数。</summary>
    /// <param name="info">从文档目录或楼层边界取得的标高快照。</param>
    /// <returns>保留原 ID 和绝对高程的标高对象。</returns>
    public static implicit operator Level(LevelInfo info) => new(info.Id, info.Elevation);
}
