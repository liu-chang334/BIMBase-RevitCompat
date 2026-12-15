using System.Runtime.InteropServices;

namespace BIMBase.Structure.DB;

[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct Point3(double X, double Y, double Z);
