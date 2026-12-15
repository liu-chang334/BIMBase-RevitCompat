using System.Runtime.InteropServices;

namespace BIMBase.Structure.DB;

/// <summary>三维坐标，对应原生 BR_Point。定位点使用工程绝对坐标，作为方向向量时各分量无量纲。</summary>
/// <param name="X">X 轴分量，表示位置时单位为英尺。</param>
/// <param name="Y">Y 轴分量，表示位置时单位为英尺。</param>
/// <param name="Z">Z 轴分量，表示位置时为绝对高程，单位为英尺。</param>
[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct Point3(double X, double Y, double Z);
