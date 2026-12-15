using System;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.DB;

/// <summary>当前会话的族类型快照。按族分组、按类型选型，提交时由原生层解析截面。</summary>
/// <param name="Id">创建构件时传递的类型 ID，仅在当前会话内有效。</param>
/// <param name="FamilyId">族分组 ID。同一类别下截面类型名相同的工程截面共享此值。</param>
/// <param name="Section">工程中标准截面的业务键。临时矩形类型使用默认键。</param>
/// <param name="FamilyName">族的显示名称，工程截面通常取自原生截面类型名。</param>
/// <param name="Name">具体规格的显示名称，工程截面名称附带数据 ID。</param>
/// <param name="Category">选型类别。结构柱单独选型，梁和支撑共用结构框架类型。</param>
public sealed record FamilySymbol(long Id, long FamilyId, BusinessKey Section, string FamilyName, string Name,
                                  StructuralCategory Category)
{
    /// <summary>截面包围盒的宽度，单位为英尺。</summary>
    public double Width { get; init; }

    /// <summary>截面包围盒的高度，单位为英尺。</summary>
    public double Height { get; init; }

    /// <summary>指示快照是否缺少截面业务键。提交时解析临时截面不会回写此快照。</summary>
    public bool IsPending => Section == default;

    /// <summary>供界面显示的英文类别名。业务判断使用 <see cref="Category"/>。</summary>
    /// <exception cref="InvalidOperationException">类别值不属于当前支持的结构类别。</exception>
    public string CategoryName => Category switch
    {
        StructuralCategory.Columns => "Structural Columns",
        StructuralCategory.Framing => "Structural Framing",
        _ => throw new InvalidOperationException($"未知的结构类别 {Category}。")
    };

    /// <summary>当前接口无需显式激活类型，始终返回 true。放置时仍会核对会话和类别。</summary>
    public bool IsActive => true;
}
