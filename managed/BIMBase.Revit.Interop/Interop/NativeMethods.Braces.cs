using System.Runtime.InteropServices;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.Interop;

internal static partial class NativeMethods
{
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

    [LibraryImport(Library, EntryPoint = "br_preview_braces")]
    internal static partial int PreviewBraces(ulong session, ref BraceInput input, out BraceResult preview);

    [LibraryImport(Library, EntryPoint = "br_stage_braces")]
    internal static partial int StageBraces(ulong session, long previewId);
}
