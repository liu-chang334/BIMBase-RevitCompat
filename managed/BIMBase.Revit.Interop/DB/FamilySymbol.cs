using System;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.DB;

/// <summary>当前会话的族类型。按 FamilyId 分组，按 Id 选型，Section 关联工程截面。</summary>
public sealed record FamilySymbol(long Id, long FamilyId, BusinessKey Section, string FamilyName, string Name,
                                  StructuralCategory Category)
{
    /// <summary>截面包围盒的宽度和高度，单位为英尺。</summary>
    public double Width { get; init; }
    public double Height { get; init; }
    public bool IsPending => Section == default;

    // 供界面显示。外部插件按 Category 枚举判断构件类别。
    public string CategoryName => Category switch
    {
        StructuralCategory.Columns => "Structural Columns",
        StructuralCategory.Framing => "Structural Framing",
        _ => throw new InvalidOperationException($"未知的结构类别 {Category}。")
    };

    // 工程中的标准截面已可用于建模。
    public bool IsActive => true;
}
