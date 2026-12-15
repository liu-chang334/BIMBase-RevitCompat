namespace BIMBase.Structure.DB.Structure;

/// <summary>独立支撑的批量操作参数。预览与提交使用同一组设置。</summary>
/// <param name="Action">要预览的操作，决定本次使用哪些参数。</param>
/// <param name="WidthMm">新增或更换截面时的矩形宽度，单位为毫米，须为正整数。</param>
/// <param name="HeightMm">新增或更换截面时的矩形高度，单位为毫米，须为正整数。</param>
/// <param name="Material">材料等级。留空时新增支撑随楼层，编辑支撑保留原材料。</param>
/// <param name="ChangeSection">编辑时是否按指定宽高更换截面。</param>
/// <param name="Cross">补齐时是否检查两个对角方向以生成交叉支撑。</param>
/// <param name="StartOffset">新增支撑低端沿 Z 轴的偏移量，单位为英尺。</param>
/// <param name="EndOffset">新增支撑高端沿 Z 轴的偏移量，单位为英尺。</param>
public sealed record BraceOptions(BraceAction Action, int WidthMm = 200, int HeightMm = 200,
    StructuralMaterial? Material = null, bool ChangeSection = false, bool Cross = false,
    double StartOffset = 0, double EndOffset = 0);
