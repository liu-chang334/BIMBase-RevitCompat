using System;
using System.Runtime.InteropServices;
using System.Text;
using BIMBase.Structure.Exceptions;

[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory | DllImportSearchPath.SafeDirectories)]

namespace BIMBase.Structure.Interop;

// 与 native/include/bimbase_revit.h 对应。原生层保留返回指针的所有权。
// Windows x64 使用统一的本机调用约定。由 LibraryImport 源生成器实现下面的分部方法。
internal static partial class NativeMethods
{
    private const string Library = "BIMBase.Revit.Native.dll";
    internal const int AbiVersion = 3;
    internal const int Ok = 0;
    internal const int RollbackUnconfirmed = 2;

    [LibraryImport(Library, EntryPoint = "br_last_error")]
    internal static partial IntPtr LastError();

    internal static void Check(int status)
    {
        if (status == Ok)
            return;

        // 下次调用会覆盖当前线程的诊断，需先复制。
        IntPtr pointer = LastError();
        int length = 0;
        if (pointer != IntPtr.Zero)
            while (Marshal.ReadByte(pointer, length) != 0)
                ++length;
        var bytes = new byte[length];
        if (length > 0)
            Marshal.Copy(pointer, bytes, 0, length);
        string message = Encoding.UTF8.GetString(bytes);
        throw new InteropException(status, string.IsNullOrEmpty(message) ? $"BIMBase 调用失败，状态码 {status}。" : message);
    }

#if NETFRAMEWORK
    // net48 的生成器转发给 CLR，手动传入以零结尾的 UTF-8，避免事务名走系统代码页。
    internal static unsafe int Begin(int abi, string name, out ulong session, out int levels, out int familySymbolCount)
    {
        byte[] utf8 = Encoding.UTF8.GetBytes(name + '\0');
        fixed (byte* pointer = utf8)
            return BeginUtf8(abi, (IntPtr)pointer, out session, out levels, out familySymbolCount);
    }

    [LibraryImport(Library, EntryPoint = "br_begin")]
    private static partial int BeginUtf8(int abi, IntPtr name, out ulong session, out int levels, out int familySymbolCount);
#else
    [LibraryImport(Library, EntryPoint = "br_begin", StringMarshalling = StringMarshalling.Utf8)]
    internal static partial int Begin(int abi, string name, out ulong session, out int levels, out int familySymbolCount);
#endif

    [LibraryImport(Library, EntryPoint = "br_commit")]
    internal static partial int Commit(ulong session);

    [LibraryImport(Library, EntryPoint = "br_rollback")]
    internal static partial int RollBack(ulong session);

    [LibraryImport(Library, EntryPoint = "br_close")]
    internal static partial int Close(ulong session);
}
