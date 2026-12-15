using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <remarks>框架替换先核对已有构件数，再在提交时按快照替换。</remarks>
public sealed partial class Document
{
    /// <summary>首次调用时获取工程构件快照，后续统计复用同一快照。</summary>
    /// <returns>重建标记与 GUID 匹配的柱、梁和独立支撑总数，排除桁架所属支撑。</returns>
    public int GetGeneratedFrameCount()
    {
        // 保留本次快照的计数，确认替换时将同一数值传回原生层。
        NativeMethods.Check(NativeMethods.FrameCount(Transaction.Session, out int count));
        return count;
    }

    /// <summary>在添加新构件前启用框架替换，提交时移除旧框架并标记新构件。</summary>
    /// <param name="confirmedCount">调用方核对过的 GetGeneratedFrameCount 返回值，允许为 0。</param>
    public void PrepareFrameReplacement(int confirmedCount) =>
        Transaction.Write(session => NativeMethods.PrepareFrame(session, confirmedCount));
}
