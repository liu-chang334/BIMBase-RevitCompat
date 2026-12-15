using System;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <remarks>支撑操作使用工程快照预览，确认后随当前事务提交。</remarks>
public sealed partial class Document
{
    /// <summary>预览工程内独立支撑的批量操作，不修改工程。重新生成预览会使旧方案失效。</summary>
    /// <param name="options">批处理动作及其截面、材料和布置参数。</param>
    /// <returns>当前会话的方案标识及预计影响、剩余数量。</returns>
    /// <exception cref="ArgumentNullException">未提供批量操作参数。</exception>
    public BracePreview PreviewBraces(BraceOptions options)
    {
        if (options == null)
            throw new ArgumentNullException(nameof(options));
        // 原生层用整数表示开关。未指定材料时，编辑传 -1 保留原值，其他操作传 0 随楼层。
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
        // 预览结果包含方案 ID，暂存时据此确认用户核对过的操作范围。
        NativeMethods.Check(NativeMethods.PreviewBraces(Transaction.Session, ref input, out var result));
        return new BracePreview(result);
    }

    /// <summary>暂存确认的支撑方案，随后需提交事务。不能与构件创建或框架替换混用。</summary>
    /// <param name="preview">当前会话最新且影响数量大于零的预览，编辑时须指定截面或材料变更。</param>
    /// <exception cref="ArgumentNullException">未提供待确认的预览结果。</exception>
    public void StageBraces(BracePreview preview) =>
        Transaction.Write(session =>
            NativeMethods.StageBraces(session, preview?.Id ?? throw new ArgumentNullException(nameof(preview))));
}
