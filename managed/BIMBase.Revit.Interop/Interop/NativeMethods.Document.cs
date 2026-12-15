using System;
using System.Runtime.InteropServices;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.Interop;

internal static partial class NativeMethods
{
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
    internal struct FamilySymbol
    {
        internal long Id, FamilyId;
        internal BusinessKey Section;
        internal IntPtr FamilyName, Name;
        internal int Category;
        internal double Width, Height;
    }

    [LibraryImport(Library, EntryPoint = "br_level")]
    internal static partial int Level(ulong session, int index, out LevelData level);

    [LibraryImport(Library, EntryPoint = "br_symbol")]
    internal static partial int GetFamilySymbol(ulong session, int index, out FamilySymbol familySymbol);

    [LibraryImport(Library, EntryPoint = "br_set_material")]
    internal static partial int SetMaterial(ulong session, long instance, StructuralMaterial material);

    [LibraryImport(Library, EntryPoint = "br_frame_count")]
    internal static partial int FrameCount(ulong session, out int count);

    [LibraryImport(Library, EntryPoint = "br_prepare_frame")]
    internal static partial int PrepareFrame(ulong session, int confirmedCount);

    [LibraryImport(Library, EntryPoint = "br_set_level")]
    internal static partial int SetLevel(ulong session, long instance, StructuralParameter parameter, long level);

    [LibraryImport(Library, EntryPoint = "br_set_offset")]
    internal static partial int SetOffset(ulong session, long instance, StructuralParameter parameter, double feet);

    [LibraryImport(Library, EntryPoint = "br_instance_key")]
    internal static partial int InstanceKey(ulong session, long instance, out BusinessKey key);
}
