using System;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

public sealed partial class Document
{
    /// <summary>预览当前工程内独立支撑的批量操作。再次预览会使旧结果失效。</summary>
    public BracePreview PreviewBraces(BraceOptions options)
    {
        if (options == null)
            throw new ArgumentNullException(nameof(options));
        var input = new NativeMethods.BraceInput
        {
            Action = options.Action,
            WidthMm = options.WidthMm,
            HeightMm = options.HeightMm,
            Material = options.Material.HasValue ? (int)options.Material.Value : options.Action == BraceAction.Edit ? -1 : 0,
            ChangeSection = options.ChangeSection ? 1 : 0,
            Cross = options.Cross ? 1 : 0,
            StartOffset = options.StartOffset,
            EndOffset = options.EndOffset
        };
        NativeMethods.Check(NativeMethods.PreviewBraces(Transaction.Session, ref input, out var result));
        return new BracePreview(result);
    }

    /// <summary>只暂存最新预览。必须另行调用 Commit，不可与框架生成混用。</summary>
    public void StageBraces(BracePreview preview) =>
        Transaction.Write(session =>
            NativeMethods.StageBraces(session, preview?.Id ?? throw new ArgumentNullException(nameof(preview))));
}
