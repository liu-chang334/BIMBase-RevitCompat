using System.Runtime.InteropServices;

namespace BIMBase.Structure.DB;

/// <summary>文档标高目录中的只读条目，表示结构楼层边界或独立的工程统一标高。</summary>
/// <param name="Id">当前会话内的标高 ID，供设置构件约束时使用。</param>
/// <param name="Elevation">标高的绝对高程，单位为英尺。</param>
[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct LevelInfo(long Id, double Elevation);
