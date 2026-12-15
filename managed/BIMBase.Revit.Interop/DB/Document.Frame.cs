using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

public sealed partial class Document
{
    /// <summary>读取工程内带有框架标记且 GUID 匹配的构件数，并保存本次事务的工程快照。</summary>
    public int GetGeneratedFrameCount()
    {
        NativeMethods.Check(NativeMethods.FrameCount(Transaction.Session, out int count));
        return count;
    }

    /// <summary>调用方确认后，在添加构件前启用框架替换模式。仅在 Commit 时替换并标记新框架。</summary>
    public void PrepareFrameReplacement(int confirmedCount) =>
        Transaction.Write(session => NativeMethods.PrepareFrame(session, confirmedCount));
}
