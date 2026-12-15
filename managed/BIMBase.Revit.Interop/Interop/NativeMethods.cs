using System;
using System.Runtime.InteropServices;
using System.Text;
using BIMBase.Structure.Exceptions;

// 仅从程序集所在目录和运行时认可的安全目录解析原生依赖。
[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory | DllImportSearchPath.SafeDirectories)]

namespace BIMBase.Structure.Interop;

/// <summary>声明 BIMBase 原生 DLL 的 Windows x64 C 接口，签名与 native/include/bimbase_revit.h 对齐。</summary>
internal static partial class NativeMethods
{
    /// <summary>原生建模接口所在的动态库文件名。</summary>
    private const string Library = "BIMBase.Revit.Native.dll";

    /// <summary>开启会话时请求的 ABI 版本。第 5 版增加轴线创建、读取和命名入口。</summary>
    internal const int AbiVersion = 5;

    /// <summary>原生调用成功的状态码，对应 BR_OK。</summary>
    internal const int Ok = 0;

    /// <summary>无法确认工程已恢复时的状态码，对应 BR_ROLLBACK_UNCONFIRMED。</summary>
    internal const int RollbackUnconfirmed = 2;

    /// <summary>读取当前线程最近一次原生调用的错误信息。</summary>
    /// <returns>原生层持有的 UTF-8 字符串指针，须在下次调用前复制，不可由托管层释放。</returns>
    [LibraryImport(Library, EntryPoint = "br_last_error")]
    internal static partial IntPtr LastError();

    /// <summary>检查原生状态码。失败时立即复制线程诊断并转换为托管异常。</summary>
    /// <param name="status">当前原生调用返回的状态码。</param>
    /// <exception cref="InteropException">状态码非零，异常保留原生状态码和诊断文本。</exception>
    internal static void Check(int status)
    {
        if (status == Ok)
            return;

        // 下次调用会覆盖当前线程的诊断，需先复制。
        IntPtr pointer = LastError();
        // 统计首个零字节之前的 UTF-8 字节数。
        int length = 0;
        if (pointer != IntPtr.Zero)
            while (Marshal.ReadByte(pointer, length) != 0)
                ++length;
        // 将原生缓冲区内容复制到托管数组，避免跨调用保留指针。
        var bytes = new byte[length];
        if (length > 0)
            Marshal.Copy(pointer, bytes, 0, length);
        // 没有可用诊断时，异常消息至少包含原始状态码。
        string message = Encoding.UTF8.GetString(bytes);
        throw new InteropException(status, string.IsNullOrEmpty(message) ? $"BIMBase 调用失败，状态码 {status}。" : message);
    }

#if NETFRAMEWORK
    /// <summary>在 net48 下手动编码事务名，避免 CLR 按系统代码页封送。</summary>
    /// <param name="abi">托管层请求的 C ABI 版本号。</param>
    /// <param name="name">托管事务名称，将编码为以零字节结尾的 UTF-8 字符串。</param>
    /// <param name="session">成功时输出独占会话句柄，最终须调用 Close 释放。</param>
    /// <param name="levels">输出标高目录条目数，包含独立层顶。</param>
    /// <param name="familySymbolCount">输出当前工程的族类型目录条目数。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    internal static unsafe int Begin(int abi, string name, out ulong session, out int levels, out int familySymbolCount)
    {
        // 补上字符串终止符，并在调用期间固定字节数组的地址。
        byte[] utf8 = Encoding.UTF8.GetBytes(name + '\0');
        fixed (byte* pointer = utf8)
            return BeginUtf8(abi, (IntPtr)pointer, out session, out levels, out familySymbolCount);
    }

    /// <summary>通过 net48 的原生入口为当前可编辑工程创建会话。</summary>
    /// <param name="abi">托管层请求的 C ABI 版本号。</param>
    /// <param name="name">以零字节结尾的 UTF-8 名称指针，仅在本次调用期间有效。</param>
    /// <param name="session">成功时输出独占会话句柄，最终须调用 Close 释放。</param>
    /// <param name="levels">输出标高目录条目数，包含独立层顶。</param>
    /// <param name="familySymbolCount">输出当前工程的族类型目录条目数。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_begin")]
    private static partial int BeginUtf8(int abi, IntPtr name, out ulong session, out int levels, out int familySymbolCount);
#else
    /// <summary>为当前可编辑工程创建会话并返回初始目录规模。</summary>
    /// <param name="abi">托管层请求的 C ABI 版本号。</param>
    /// <param name="name">用于撤销组的事务名称，由源生成器按 UTF-8 封送。</param>
    /// <param name="session">成功时输出独占会话句柄，最终须调用 Close 释放。</param>
    /// <param name="levels">输出标高目录条目数，包含独立层顶。</param>
    /// <param name="familySymbolCount">输出当前工程的族类型目录条目数。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_begin", StringMarshalling = StringMarshalling.Utf8)]
    internal static partial int Begin(int abi, string name, out ulong session, out int levels, out int familySymbolCount);
#endif

    /// <summary>提交暂存操作并保留会话，供调用方读取新构件的业务键。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_commit")]
    internal static partial int Commit(ulong session);

    /// <summary>放弃本事务尚未提交的操作，调用后仍须关闭会话。</summary>
    /// <param name="session">需要回滚且尚未关闭的会话句柄。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_rollback")]
    internal static partial int RollBack(ulong session);

    /// <summary>释放会话和目录资源。关闭后不能再使用临时 ID 和借用指针。</summary>
    /// <param name="session">需在启动线程释放的有效会话句柄。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_close")]
    internal static partial int Close(ulong session);
}
