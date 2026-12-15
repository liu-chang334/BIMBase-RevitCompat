using System;
using System.Runtime.InteropServices;

namespace BIMBase.Structure.Interop;

/// <remarks>轴线复用 BR_Curve 的英尺坐标和 BR_Id 的会话标识。轴号按 Windows UTF-16 传递。</remarks>
internal static partial class NativeMethods
{
    /// <summary>按直线或圆弧暂存一根轴线。</summary>
    /// <param name="session">可写事务的会话句柄。</param>
    /// <param name="curve">只读输入的有向模型基线，坐标单位为英尺。</param>
    /// <param name="grid">成功时输出本会话中的轴线标识。</param>
    /// <returns>原生状态码，非零时应立即复制诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_create_grid")]
    internal static partial int CreateGrid(ulong session, ref CurveData curve, out long grid);

    /// <summary>读取暂存或已提交的轴线。</summary>
    /// <param name="session">创建该轴线的会话句柄。</param>
    /// <param name="grid">轴线的会话标识。</param>
    /// <param name="curve">输出当前轴线的有向模型基线，坐标单位为英尺。</param>
    /// <param name="name">原生层持有的 UTF-16 轴号指针。下次调用前须完成复制，不可释放。</param>
    /// <returns>原生状态码，非零时应立即复制诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_grid")]
    internal static partial int GetGrid(ulong session, long grid, out CurveData curve, out IntPtr name);

    /// <summary>在两个目标框架下都只在调用期间固定 UTF-16 字符串，由原生层复制轴号。</summary>
    /// <param name="session">可写事务的会话句柄。</param>
    /// <param name="grid">暂存轴线的会话标识。</param>
    /// <param name="name">已排除内嵌空字符的轴号。</param>
    /// <returns>原生状态码，非零时应立即复制诊断。</returns>
    internal static unsafe int SetGridName(ulong session, long grid, string name)
    {
        fixed (char* pointer = name)
            return SetGridNameUtf16(session, grid, (IntPtr)pointer);
    }

    /// <summary>为当前会话内的暂存轴线设置以空字符结尾的 UTF-16 轴号。</summary>
    [LibraryImport(Library, EntryPoint = "br_set_grid_name")]
    private static partial int SetGridNameUtf16(ulong session, long grid, IntPtr name);
}
