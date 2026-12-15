using System.Runtime.InteropServices;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.Interop;

internal static partial class NativeMethods
{
    internal enum CurveKind : int { Line = 1, Arc = 2 }

    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct CurveData
    {
        internal CurveKind Kind;
        internal Point3 Start, End, PointOnArc;
    }

    [LibraryImport(Library, EntryPoint = "br_rectangular_symbol")]
    internal static partial int RectangularFamilySymbol(ulong session, StructuralCategory category,
                                                        int widthMm, int heightMm, out FamilySymbol familySymbol);

    [LibraryImport(Library, EntryPoint = "br_new_column")]
    internal static partial int NewColumn(ulong session, Point3 point, long familySymbolId, long level, out long instance);

    [LibraryImport(Library, EntryPoint = "br_new_framing")]
    internal static partial int NewFraming(ulong session, Point3 start, Point3 end, long familySymbolId, long level,
                                           StructuralKind kind, out long instance);

    [LibraryImport(Library, EntryPoint = "br_new_family_instance")]
    internal static partial int NewFamilyInstance(ulong session, ref CurveData curve, long familySymbolId, long level,
                                                  StructuralType structuralType, out long instance);
}
