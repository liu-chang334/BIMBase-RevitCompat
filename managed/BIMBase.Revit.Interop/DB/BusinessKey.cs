using System.Runtime.InteropServices;

namespace BIMBase.Structure.DB;

/// <summary>BIMBase 工程内的业务键，对应原生 BR_Key。构件与其引用的截面各有自己的键。</summary>
/// <param name="ClassId">业务对象所属的数据类 ID。</param>
/// <param name="DataId">该数据类中具体记录的 ID。</param>
[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct BusinessKey(long ClassId, long DataId);
