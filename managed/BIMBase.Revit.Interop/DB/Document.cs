using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <summary>当前事务的结构工程，持有标高和类型目录，并提供创建、查询及修改入口。</summary>
public sealed partial class Document
{
    private readonly HashSet<Level> _knownLevels = new();
    private readonly HashSet<FamilySymbol> _knownSymbols = new();

    internal Transaction Transaction { get; }

    /// <summary>创建当前工程中的族实例和临时矩形类型。</summary>
    public Creation.Document Create { get; }

    /// <summary>按标高升序排列的快照，含最后一个结构楼层的层顶。Elevation 单位为英尺。</summary>
    public IReadOnlyList<LevelInfo> Levels { get; }
    /// <summary>真实楼层，排除仅表示层顶的标高。相邻楼层可通过 Top.Id 和 Base.Id 判断连续性。</summary>
    public IReadOnlyList<StoreyInfo> Storeys { get; }
    /// <summary>可用截面快照。按 FamilyId 分组，用 Id 选择类型，Section 标识原生截面。</summary>
    public IReadOnlyList<FamilySymbol> FamilySymbols { get; }

    internal Document(Transaction transaction, int levelCount, int familySymbolCount)
    {
        Transaction = transaction;
        ulong session = transaction.Session;

        var levels = new LevelInfo[levelCount];
        var storeys = new List<StoreyInfo>();
        NativeMethods.LevelData previous = default;
        for (int i = 0; i < levels.Length; ++i)
        {
            NativeMethods.Check(NativeMethods.Level(session, i, out var level));
            levels[i] = new LevelInfo(level.Id, level.Elevation);
            _knownLevels.Add(levels[i]);
            if (previous.Height > 0)
                storeys.Add(new StoreyInfo(previous.Number, levels[i - 1], levels[i], previous.Height));
            previous = level;
        }
        Levels = Array.AsReadOnly(levels);
        Storeys = storeys.AsReadOnly();

        var familySymbols = new FamilySymbol[familySymbolCount];
        for (int i = 0; i < familySymbols.Length; ++i)
        {
            NativeMethods.Check(NativeMethods.GetFamilySymbol(session, i, out var familySymbol));
            familySymbols[i] = CopyFamilySymbol(familySymbol);
        }
        FamilySymbols = Array.AsReadOnly(familySymbols);
        Create = new Creation.Document(this);
    }

    internal FamilySymbol CopyFamilySymbol(NativeMethods.FamilySymbol familySymbol)
    {
        if (familySymbol.Category is not (NativeMethods.Columns or NativeMethods.Framing))
            throw new InvalidOperationException($"未知的结构类别 {familySymbol.Category}。");
        var symbol = new FamilySymbol(familySymbol.Id, familySymbol.FamilyId, familySymbol.Section,
            Marshal.PtrToStringUni(familySymbol.FamilyName) ?? string.Empty,
            Marshal.PtrToStringUni(familySymbol.Name) ?? string.Empty, (StructuralCategory)familySymbol.Category)
        {
            Width = familySymbol.Width,
            Height = familySymbol.Height
        };
        // 目录和临时类型走同一条登记路径，避免用修改过的快照冒用其他类型的 Id。
        _knownSymbols.Add(symbol);
        return symbol;
    }

    internal void ValidateFramingPlacement(FamilySymbol symbol, Level level)
    {
        if (symbol is null)
            throw new ArgumentNullException(nameof(symbol));
        if (level is null)
            throw new ArgumentNullException(nameof(level));
        if (!_knownSymbols.Contains(symbol) || !symbol.IsActive || symbol.Category != StructuralCategory.Framing)
            throw new ArgumentException("请选择本事务中有效的结构框架类型。", nameof(symbol));
        if (!_knownLevels.Contains(level))
            throw new ArgumentException("请选择本事务中的标高。", nameof(level));
    }

    /// <summary>在 Commit 成功后、Dispose 之前取得实例的 BIMBase 业务键。</summary>
    public BusinessKey GetInstanceKey(long instance)
    {
        NativeMethods.Check(NativeMethods.InstanceKey(Transaction.Session, instance, out var key));
        return key;
    }
}
