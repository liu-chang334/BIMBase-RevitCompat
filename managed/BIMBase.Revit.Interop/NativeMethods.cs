using System.Runtime.InteropServices;

namespace BIMBase.Revit.Interop;

// 与 native/include/bimbase_revit.h 对应。原生层保留返回指针的所有权。
internal static partial class NativeMethods
{
    private const string Library = "BIMBase.Revit.Native.dll";
    internal const int AbiVersion = 1;
    internal const int Ok = 0;
    internal const int RollbackUnconfirmed = 2;
    internal const int Columns = 1;
    internal const int Framing = 2;

    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct Symbol
    {
        internal long Id, FamilyId;
        internal BusinessKey Section;
        internal nint FamilyName, Name;
        internal int Category;
    }

    [LibraryImport(Library, EntryPoint = "br_last_error")]
    internal static partial nint LastError();

    internal static void Check(int status)
    {
        if (status == Ok)
            return;

        // 下次调用会覆盖当前线程的诊断，需先复制。
        string? message = Marshal.PtrToStringUTF8(LastError());
        throw new InteropException(status, string.IsNullOrEmpty(message) ? $"BIMBase 调用失败，状态码 {status}。" : message);
    }

    [LibraryImport(Library, EntryPoint = "br_begin", StringMarshalling = StringMarshalling.Utf8)]
    internal static partial int Begin(int abi, string name, out ulong session, out int levels, out int symbols);

    [LibraryImport(Library, EntryPoint = "br_level")]
    internal static partial int Level(ulong session, int index, out LevelInfo level);

    [LibraryImport(Library, EntryPoint = "br_symbol")]
    internal static partial int GetSymbol(ulong session, int index, out Symbol symbol);

    [LibraryImport(Library, EntryPoint = "br_new_column")]
    internal static partial int NewColumn(ulong session, Point3 point, long symbol, long level, out long instance);

    [LibraryImport(Library, EntryPoint = "br_new_framing")]
    internal static partial int NewFraming(ulong session, Point3 start, Point3 end, long symbol, long level,
                                          StructuralKind kind, out long instance);

    [LibraryImport(Library, EntryPoint = "br_set_level")]
    internal static partial int SetLevel(ulong session, long instance, StructuralParameter parameter, long level);

    [LibraryImport(Library, EntryPoint = "br_set_offset")]
    internal static partial int SetOffset(ulong session, long instance, StructuralParameter parameter, double feet);

    [LibraryImport(Library, EntryPoint = "br_commit")]
    internal static partial int Commit(ulong session);

    [LibraryImport(Library, EntryPoint = "br_instance_key")]
    internal static partial int InstanceKey(ulong session, long instance, out BusinessKey key);

    [LibraryImport(Library, EntryPoint = "br_rollback")]
    internal static partial int RollBack(ulong session);

    [LibraryImport(Library, EntryPoint = "br_close")]
    internal static partial int Close(ulong session);
}
