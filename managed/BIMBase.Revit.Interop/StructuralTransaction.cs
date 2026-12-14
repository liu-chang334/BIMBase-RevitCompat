using System;
using System.Collections.Generic;
using System.Threading;

namespace BIMBase.Revit.Interop;

public sealed class InteropException : InvalidOperationException
{
    internal InteropException(int status, string message) : base(message) => Status = status;

    public int Status { get; }
    public bool RollbackUnconfirmed => Status == NativeMethods.RollbackUnconfirmed;
}

/// <summary>
/// 在 BIMBase 主线程上用 using 管理一次命令事务。长度单位为英尺，所有 Id 只在本次会话有效。
/// </summary>
public sealed partial class StructuralTransaction : IDisposable
{
    private readonly int _threadId = Environment.CurrentManagedThreadId;
    private ulong _session;
    private Exception? _writeFailure;

    /// <summary>按标高升序排列的快照，含最后一个结构楼层的层顶。Elevation 单位为英尺。</summary>
    public IReadOnlyList<LevelInfo> Levels { get; }
    /// <summary>真实楼层，排除仅表示层顶的标高。相邻楼层可通过 Top.Id 和 Base.Id 判断连续性。</summary>
    public IReadOnlyList<StoreyInfo> Storeys { get; }
    /// <summary>可用截面快照。按 FamilyId 分组，用 Id 选择类型，Section 标识原生截面。</summary>
    public IReadOnlyList<SymbolInfo> Symbols { get; }

    /// <summary>从当前可编辑工程打开独占会话。即使取消、切换工程或调用失败，也要在同一线程释放。</summary>
    public static StructuralTransaction Start(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
            throw new ArgumentException("事务名不能为空。", nameof(name));
        if (name.IndexOf('\0') >= 0)
            throw new ArgumentException("事务名不能包含空字符。", nameof(name));
        return new StructuralTransaction(name);
    }

    private StructuralTransaction(string name)
    {
        NativeMethods.Check(NativeMethods.Begin(NativeMethods.AbiVersion, name, out _session, out int levelCount, out int symbolCount));
        try
        {
            var levels = new LevelInfo[levelCount];
            var storeys = new List<StoreyInfo>();
            NativeMethods.LevelData previous = default;
            for (int i = 0; i < levels.Length; ++i)
            {
                NativeMethods.Check(NativeMethods.Level(_session, i, out var level));
                levels[i] = new LevelInfo(level.Id, level.Elevation);
                if (previous.Height > 0)
                    storeys.Add(new StoreyInfo(previous.Number, levels[i - 1], levels[i], previous.Height));
                previous = level;
            }
            Levels = Array.AsReadOnly(levels);
            Storeys = storeys.AsReadOnly();

            var symbols = new SymbolInfo[symbolCount];
            for (int i = 0; i < symbols.Length; ++i)
            {
                NativeMethods.Check(NativeMethods.GetSymbol(_session, i, out var symbol));
                symbols[i] = CopySymbol(symbol);
            }
            Symbols = Array.AsReadOnly(symbols);
        }
        catch (Exception error)
        {
            try { Dispose(); }
            catch (Exception closeError) { throw new AggregateException(error, closeError); }
            throw;
        }
    }

    private ulong Session
    {
        get
        {
            if (_session == 0)
                throw new ObjectDisposedException(nameof(StructuralTransaction));
            if (_threadId != Environment.CurrentManagedThreadId)
                throw new InvalidOperationException("请在启动事务的 BIMBase 主线程上调用。");
            return _session;
        }
    }

    // 原插件可能吞掉建模异常后继续 Commit。托管侧在进入原生层前拒绝的写入也必须阻止提交。
    private void Write(Func<ulong, int> operation)
    {
        if (Volatile.Read(ref _writeFailure) is { } failure)
            throw new InvalidOperationException($"事务已中止，请回滚。{failure.Message}", failure);
        try
        {
            NativeMethods.Check(operation(Session));
        }
        catch (Exception error)
        {
            Interlocked.CompareExchange(ref _writeFailure, error, null);
            throw;
        }
    }

    /// <summary>暂存柱，返回临时实例 ID。传入零 Z 放置点、柱类型 ID 和初始标高 ID，再设置底、顶标高。</summary>
    public long NewColumn(Point3 point, long symbol, long level)
    {
        long instance = 0;
        Write(session => NativeMethods.NewColumn(session, point, symbol, level, out instance));
        return instance;
    }

    /// <summary>暂存直梁或斜撑，返回临时实例 ID。端点为绝对坐标。梁传顶标高，斜撑传底标高并另设 ReferenceLevel。</summary>
    public long NewFraming(Point3 start, Point3 end, long symbol, long level, StructuralKind kind)
    {
        long instance = 0;
        Write(session => NativeMethods.NewFraming(session, start, end, symbol, level, kind, out instance));
        return instance;
    }

    /// <summary>柱支持 BaseLevel 和 TopLevel，斜撑支持 ReferenceLevel。level 是标高 ID。</summary>
    public void SetLevel(long instance, StructuralParameter parameter, long level) =>
        Write(session => NativeMethods.SetLevel(session, instance, parameter, level));

    /// <summary>按英尺设置柱的 BaseOffset 或 TopOffset。</summary>
    public void SetOffset(long instance, StructuralParameter parameter, double feet) =>
        Write(session => NativeMethods.SetOffset(session, instance, parameter, feet));

    /// <summary>提交全部暂存操作。空事务也可成功。首次写入异常会阻止提交。</summary>
    public void Commit() => Write(NativeMethods.Commit);

    /// <summary>丢弃尚未提交的操作。无法确认回滚时检查 InteropException.RollbackUnconfirmed。</summary>
    public void RollBack() => NativeMethods.Check(NativeMethods.RollBack(Session));

    /// <summary>在 Commit 成功后、Dispose 之前取得实例的 BIMBase 业务键。</summary>
    public BusinessKey GetInstanceKey(long instance)
    {
        NativeMethods.Check(NativeMethods.InstanceKey(Session, instance, out var key));
        return key;
    }

    // br_close 丢弃待写入的构件。终结器线程无法操作宿主会话。
    public void Dispose()
    {
        if (_session == 0)
            return;
        NativeMethods.Check(NativeMethods.Close(Session));
        _session = 0;
    }
}
