using System;

namespace BIMBase.Revit.Interop;

public enum BraceAction { Add, Edit, DeleteAll, KeepPerimeter }

/// <summary>矩形尺寸用整数毫米，Z 偏移用英尺。编辑时 Material 为 null 表示保留原材料。</summary>
public sealed record BraceOptions(BraceAction Action, int WidthMm = 200, int HeightMm = 200,
    StructuralMaterial? Material = null, bool ChangeSection = false, bool Cross = false,
    double StartOffset = 0, double EndOffset = 0);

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

public sealed partial class StructuralTransaction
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
        NativeMethods.Check(NativeMethods.PreviewBraces(Session, ref input, out var result));
        return new BracePreview(result);
    }

    /// <summary>只暂存最新预览。必须另行调用 Commit，不可与框架生成混用。</summary>
    public void StageBraces(BracePreview preview) =>
        Write(session => NativeMethods.StageBraces(session, preview?.Id ?? throw new ArgumentNullException(nameof(preview))));
}
