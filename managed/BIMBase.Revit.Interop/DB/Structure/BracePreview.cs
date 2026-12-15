using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB.Structure;

/// <summary>预览只对产生它的会话有效。Count 为影响数量，Remaining 为操作完成后的独立支撑数。</summary>
public sealed class BracePreview
{
    internal BracePreview(NativeMethods.BraceResult result)
    {
        Id = result.Id;
        Count = result.Count;
        Remaining = result.Remaining;
    }

    internal long Id { get; }
    public int Count { get; }
    public int Remaining { get; }
}
