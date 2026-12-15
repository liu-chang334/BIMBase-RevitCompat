using System.Runtime.InteropServices;

namespace BIMBase.Structure.DB;

[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct BusinessKey(long ClassId, long DataId);
