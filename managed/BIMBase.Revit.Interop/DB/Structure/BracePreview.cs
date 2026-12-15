using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB.Structure;

/// <summary>独立支撑的批量操作预览，仅在生成它的会话中有效。</summary>
public sealed class BracePreview
{
    /// <summary>复制原生预览结果，供调用方核对操作范围。</summary>
    /// <param name="result">包含方案 ID、影响数量和预计剩余数量的原生结果。</param>
    internal BracePreview(NativeMethods.BraceResult result)
    {
        Id = result.Id;
        Count = result.Count;
        Remaining = result.Remaining;
    }

    /// <summary>确认方案时使用的预览 ID。重新预览后旧 ID 失效。</summary>
    internal long Id { get; }

    /// <summary>本次预计新增、修改或删除的独立支撑数量。</summary>
    public int Count { get; }

    /// <summary>执行方案后预计保留的独立支撑总数，包含本次新增的支撑。</summary>
    public int Remaining { get; }
}
