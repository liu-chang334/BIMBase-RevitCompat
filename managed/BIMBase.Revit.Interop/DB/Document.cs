using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <summary>当前事务绑定的结构工程，提供只读目录、构件创建入口和参数操作。</summary>
public sealed partial class Document
{
    /// <summary>从工程目录登记的标高值，用于校验放置标高是否属于当前会话。</summary>
    private readonly HashSet<Level> _knownLevels = new();

    /// <summary>已登记的工程类型和临时类型，按完整记录值核对传入的选型快照。</summary>
    private readonly HashSet<FamilySymbol> _knownSymbols = new();

    /// <summary>管理本工程会话和所有暂存操作的事务。</summary>
    internal Transaction Transaction { get; }

    /// <summary>与当前文档共用事务的族实例和临时矩形类型创建入口。</summary>
    public Creation.Document Create { get; }

    /// <summary>事务开始时的结构边界和统一标高，按英尺高程升序排列。同高对象保留各自的 ID。</summary>
    /// <remarks>新标高通过 Level.Create 的返回值引用，下一次打开事务时进入此快照。</remarks>
    public IReadOnlyList<LevelInfo> Levels { get; }

    /// <summary>实际结构楼层的只读快照。可比较相邻楼层的 Top.Id 和 Base.Id 判断连续性。</summary>
    public IReadOnlyList<StoreyInfo> Storeys { get; }

    /// <summary>事务开始时的工程类型目录。后续声明的临时矩形类型单独登记，不追加到此列表。</summary>
    public IReadOnlyList<FamilySymbol> FamilySymbols { get; }

    /// <summary>读取当前会话的标高和截面目录，建立楼层快照及创建入口。</summary>
    /// <param name="transaction">已成功打开原生会话的事务。</param>
    /// <param name="levelCount">原生目录中的结构边界与统一标高总数。</param>
    /// <param name="familySymbolCount">按类别生成的族类型记录数，同一截面可对应多个类别。</param>
    internal Document(Transaction transaction, int levelCount, int familySymbolCount)
    {
        Transaction = transaction;
        // 目录查询必须使用开启本事务时取得的同一会话。
        ulong session = transaction.Session;

        // 先按原生目录组装楼层。统一标高独立追加在结构边界之后，不能插入楼层底顶之间。
        var levels = new LevelInfo[levelCount];
        // 楼层数可能少于标高数，只收集由真实层底和层顶组成的楼层。
        var storeys = new List<StoreyInfo>();

        // 前一个条目保存层底和层高，当前条目提供层顶，避免跨越楼层间隙。
        NativeMethods.LevelData previous = default;
        for (int i = 0; i < levels.Length; ++i)
        {
            // i 是从零开始的目录下标，level.Id 才是跨接口传递的标高标识。
            NativeMethods.Check(NativeMethods.Level(session, i, out var level));
            var registered = RegisterLevel(level);
            levels[i] = new LevelInfo(registered.Id, registered.Elevation);
            if (previous.Height > 0)
                storeys.Add(new StoreyInfo(previous.Number, levels[i - 1], levels[i], previous.Height));
            previous = level;
        }
        Array.Sort(levels, (a, b) => a.Elevation != b.Elevation ? a.Elevation.CompareTo(b.Elevation) : a.Id.CompareTo(b.Id));
        Levels = Array.AsReadOnly(levels);
        Storeys = storeys.AsReadOnly();

        // 保留原生目录顺序，让调用方按类别和族 ID 分组选型。
        var familySymbols = new FamilySymbol[familySymbolCount];
        for (int i = 0; i < familySymbols.Length; ++i)
        {
            // 按下标读取原生类型条目，复制后无需在托管目录中保留指针。
            NativeMethods.Check(NativeMethods.GetFamilySymbol(session, i, out var familySymbol));
            familySymbols[i] = CopyFamilySymbol(familySymbol);
        }
        FamilySymbols = Array.AsReadOnly(familySymbols);
        Create = new Creation.Document(this);
    }

    /// <summary>登记原生目录或暂存操作返回的标高，使构件放置可校验其 ID 和高程。</summary>
    internal Level RegisterLevel(NativeMethods.LevelData data)
    {
        var level = new Level(data.Id, data.Elevation);
        if (level.Id <= 0 || !_knownLevels.Add(level))
            throw new InvalidOperationException("原生标高标识无效或重复。");
        return level;
    }

    /// <summary>将原生 UTF-16 名称复制到托管内存，并在本事务中登记类型。</summary>
    /// <param name="familySymbol">原生层返回的目录条目，名称指针由原生会话持有。</param>
    /// <returns>可用于当前文档选型的族类型快照。</returns>
    /// <exception cref="InvalidOperationException">截面类别不属于结构柱或结构框架。</exception>
    internal FamilySymbol CopyFamilySymbol(NativeMethods.FamilySymbol familySymbol)
    {
        if (familySymbol.Category is not (NativeMethods.Columns or NativeMethods.Framing))
            throw new InvalidOperationException($"未知的结构类别 {familySymbol.Category}。");
        // 名称指针只在会话期间有效，托管快照保存字符串副本。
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

    /// <summary>在传递类型 ID 和标高 ID 前检查选型资格及会话归属。</summary>
    /// <param name="symbol">拟用于放置的结构族类型。</param>
    /// <param name="level">放置构件时选用的参考标高。</param>
    /// <param name="category">点式柱要求柱类型，曲线放置要求框架类型。</param>
    /// <exception cref="ArgumentNullException">族类型或标高为空。</exception>
    /// <exception cref="ArgumentException">类型未激活、类别不匹配，或类型和标高中有未登记的值。</exception>
    internal void ValidatePlacement(FamilySymbol symbol, Level level, StructuralCategory category)
    {
        if (symbol is null)
            throw new ArgumentNullException(nameof(symbol));
        if (level is null)
            throw new ArgumentNullException(nameof(level));
        if (!_knownSymbols.Contains(symbol) || !symbol.IsActive || symbol.Category != category)
            throw new ArgumentException(category == StructuralCategory.Columns
                ? "请选择本事务中有效的结构柱类型。"
                : "请选择本事务中有效的结构框架类型。", nameof(symbol));
        if (!_knownLevels.Contains(level))
            throw new ArgumentException("请选择本事务中的标高。", nameof(level));
    }

    /// <summary>提交成功后、事务释放前，按业务键和 GUID 复核已写入的构件。</summary>
    /// <param name="instance">创建构件时返回的会话内临时实例 ID。</param>
    /// <returns>构件自身的工程业务键，与其引用的截面业务键分开使用。</returns>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">事务尚未提交、实例未知，或构件已删除、撤销或替换。</exception>
    public BusinessKey GetInstanceKey(long instance)
    {
        // 原生层核对构件 GUID 后才输出工程业务键，防止返回已被替换的对象。
        NativeMethods.Check(NativeMethods.InstanceKey(Transaction.Session, instance, out var key));
        return key;
    }
}
