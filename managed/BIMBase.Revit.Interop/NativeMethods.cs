using System;
using System.Runtime.InteropServices;
using System.Text;

[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory | DllImportSearchPath.SafeDirectories)]

namespace BIMBase.Revit.Interop;

// 与 native/include/bimbase_revit.h 对应。原生层保留返回指针的所有权。
// Windows x64 使用统一的本机调用约定。由 LibraryImport 源生成器实现下面的分部方法。
internal static partial class NativeMethods
{
    private const string Library = "BIMBase.Revit.Native.dll";
    internal const int AbiVersion = 2;
    internal const int Ok = 0;
    internal const int RollbackUnconfirmed = 2;
    internal const int Columns = 1;
    internal const int Framing = 2;

    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct LevelData
    {
        internal long Id;
        internal double Elevation, Height;
        internal int Number;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct Symbol
    {
        internal long Id, FamilyId;
        internal BusinessKey Section;
        internal IntPtr FamilyName, Name;
        internal int Category;
        internal double Width, Height;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct BraceInput
    {
        internal BraceAction Action;
        internal int WidthMm, HeightMm, Material, ChangeSection, Cross;
        internal double StartOffset, EndOffset;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct BraceResult
    {
        internal long Id;
        internal int Count, Remaining;
    }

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
    internal static unsafe int Begin(int abi, string name, out ulong session, out int levels, out int symbols)
    {
        byte[] utf8 = Encoding.UTF8.GetBytes(name + '\0');
        fixed (byte* pointer = utf8)
            return BeginUtf8(abi, (IntPtr)pointer, out session, out levels, out symbols);
    }

    [LibraryImport(Library, EntryPoint = "br_begin")]
    private static partial int BeginUtf8(int abi, IntPtr name, out ulong session, out int levels, out int symbols);
#else
    [LibraryImport(Library, EntryPoint = "br_begin", StringMarshalling = StringMarshalling.Utf8)]
    internal static partial int Begin(int abi, string name, out ulong session, out int levels, out int symbols);
#endif

    [LibraryImport(Library, EntryPoint = "br_level")]
    internal static partial int Level(ulong session, int index, out LevelData level);

    [LibraryImport(Library, EntryPoint = "br_symbol")]
    internal static partial int GetSymbol(ulong session, int index, out Symbol symbol);

    [LibraryImport(Library, EntryPoint = "br_rectangular_symbol")]
    internal static partial int RectangularSymbol(ulong session, StructuralCategory category, int widthMm, int heightMm,
                                                  out Symbol symbol);

    [LibraryImport(Library, EntryPoint = "br_set_material")]
    internal static partial int SetMaterial(ulong session, long instance, StructuralMaterial material);

    [LibraryImport(Library, EntryPoint = "br_frame_count")]
    internal static partial int FrameCount(ulong session, out int count);

    [LibraryImport(Library, EntryPoint = "br_prepare_frame")]
    internal static partial int PrepareFrame(ulong session, int confirmedCount);

    [LibraryImport(Library, EntryPoint = "br_preview_braces")]
    internal static partial int PreviewBraces(ulong session, ref BraceInput input, out BraceResult preview);

    [LibraryImport(Library, EntryPoint = "br_stage_braces")]
    internal static partial int StageBraces(ulong session, long previewId);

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
