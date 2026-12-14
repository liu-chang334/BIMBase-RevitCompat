using System;
using System.Runtime.InteropServices;

namespace BIMBase.Revit.Interop;

public enum StructuralKind : int { Beam = 1, Brace = 2, Column = 3 }

/// <summary>原生截面类别。数值属于本库的 C ABI，不能直接强转为 Revit BuiltInCategory。</summary>
public enum StructuralCategory : int { Columns = NativeMethods.Columns, Framing = NativeMethods.Framing }

/// <summary>支持的五个 Revit 2027 内置参数编号，按有符号 64 位整数传递。</summary>
public enum StructuralParameter : long
{
    BaseLevel = -1001350,
    TopLevel = -1001351,
    BaseOffset = -1001357,
    TopOffset = -1001358,
    ReferenceLevel = -1001383
}

[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct Point3(double X, double Y, double Z);

[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct BusinessKey(long ClassId, long DataId);

[StructLayout(LayoutKind.Sequential, Pack = 8)]
public readonly record struct LevelInfo(long Id, double Elevation);

/// <summary>真实楼层及相邻的底、顶标高。高度单位为英尺。</summary>
public readonly record struct StoreyInfo(int Number, LevelInfo Base, LevelInfo Top, double Height);

public enum StructuralMaterial { FollowStorey = 0, C30, C40, C50, Q235, Q355 }

public sealed record SymbolInfo(long Id, long FamilyId, BusinessKey Section, string FamilyName, string Name, StructuralCategory Category)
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
