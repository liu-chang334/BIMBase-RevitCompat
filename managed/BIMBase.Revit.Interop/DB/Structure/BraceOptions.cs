namespace BIMBase.Structure.DB.Structure;

/// <summary>矩形尺寸用整数毫米，Z 偏移用英尺。编辑时 Material 为 null 表示保留原材料。</summary>
public sealed record BraceOptions(BraceAction Action, int WidthMm = 200, int HeightMm = 200,
    StructuralMaterial? Material = null, bool ChangeSection = false, bool Cross = false,
    double StartOffset = 0, double EndOffset = 0);
