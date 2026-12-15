using System.Runtime.InteropServices;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.Interop;

/// <remarks>支撑批处理先预览并取得方案 ID，再按 ID 暂存待提交方案。</remarks>
internal static partial class NativeMethods
{
    /// <summary>对应 BR_BraceOptions 的批量操作输入。原生层使用 32 位整数传递开关。</summary>
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct BraceInput
    {
        /// <summary>预览的操作类型，决定截面、材料和偏移参数的适用范围。</summary>
        internal BraceAction Action;

        /// <summary>
        /// <c>WidthMm</c> 和 <c>HeightMm</c> 分别为矩形截面宽度和高度，单位为毫米。
        /// <c>Material</c> 为材料编号，编辑时 -1 保留原材料，0 表示随楼层。
        /// <c>ChangeSection</c> 非零表示更换截面，<c>Cross</c> 非零表示按交叉形式补齐。
        /// </summary>
        internal int WidthMm, HeightMm, Material, ChangeSection, Cross;

        /// <summary><c>StartOffset</c> 为新增支撑低端的竖向偏移，<c>EndOffset</c> 为高端的竖向偏移，均以英尺计。</summary>
        internal double StartOffset, EndOffset;
    }

    /// <summary>对应 BR_BracePreview 的预览结果，包含方案标识和预计操作数量。</summary>
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct BraceResult
    {
        /// <summary>当前会话中用于确认方案的预览 ID。</summary>
        internal long Id;

        /// <summary><c>Count</c> 为本次影响的数量，<c>Remaining</c> 为操作后预计保留的独立支撑总数。</summary>
        internal int Count, Remaining;
    }

    /// <summary>根据原始工程快照计算独立支撑的操作范围，不写入工程。</summary>
    /// <param name="session">未暂存构件、框架替换或支撑批次的会话句柄。</param>
    /// <param name="input">按引用传递的只读操作参数，截面尺寸用毫米，偏移用英尺。</param>
    /// <param name="preview">成功时输出方案 ID、预计影响数量和剩余数量。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_preview_braces")]
    internal static partial int PreviewBraces(ulong session, ref BraceInput input, out BraceResult preview);

    /// <summary>锁定已确认的支撑方案，实际增删改在提交时执行。</summary>
    /// <param name="session">生成该预览的可写会话句柄。</param>
    /// <param name="previewId">本会话最新非空预览的 ID，编辑时须指定截面或材料变更。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_stage_braces")]
    internal static partial int StageBraces(ulong session, long previewId);
}
