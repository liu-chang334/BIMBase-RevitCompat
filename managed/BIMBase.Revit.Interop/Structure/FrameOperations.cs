using System;
using System.Runtime.InteropServices;

namespace BIMBase.Revit.Interop;

public sealed partial class StructuralTransaction
{
    private static SymbolInfo CopySymbol(NativeMethods.Symbol symbol)
    {
        if (symbol.Category is not (NativeMethods.Columns or NativeMethods.Framing))
            throw new InvalidOperationException($"未知的结构类别 {symbol.Category}。");
        return new SymbolInfo(symbol.Id, symbol.FamilyId, symbol.Section,
            Marshal.PtrToStringUni(symbol.FamilyName) ?? string.Empty,
            Marshal.PtrToStringUni(symbol.Name) ?? string.Empty, (StructuralCategory)symbol.Category)
        {
            Width = symbol.Width,
            Height = symbol.Height
        };
    }

    /// <summary>声明一个临时矩形类型，尺寸为整数毫米。仅当提交使用该类型的构件时才获取或创建实际截面。</summary>
    public SymbolInfo RectangularSymbol(StructuralCategory category, int widthMm, int heightMm)
    {
        NativeMethods.Symbol symbol = default;
        Write(session => NativeMethods.RectangularSymbol(session, category, widthMm, heightMm, out symbol));
        return CopySymbol(symbol);
    }

    /// <summary>设置本事务暂存构件的材料。未设置时随楼层。</summary>
    public void SetMaterial(long instance, StructuralMaterial material) =>
        Write(session => NativeMethods.SetMaterial(session, instance, material));

    /// <summary>读取工程内带有框架标记且 GUID 匹配的构件数，并保存本次事务的工程快照。</summary>
    public int GetGeneratedFrameCount()
    {
        NativeMethods.Check(NativeMethods.FrameCount(Session, out int count));
        return count;
    }

    /// <summary>调用方确认后，在添加构件前启用框架替换模式。仅在 Commit 时替换并标记新框架。</summary>
    public void PrepareFrameReplacement(int confirmedCount) =>
        Write(session => NativeMethods.PrepareFrame(session, confirmedCount));
}
