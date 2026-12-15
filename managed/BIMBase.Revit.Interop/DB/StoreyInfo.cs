namespace BIMBase.Structure.DB;

/// <summary>真实楼层及相邻的底、顶标高。高度单位为英尺。</summary>
public readonly record struct StoreyInfo(int Number, LevelInfo Base, LevelInfo Top, double Height);
