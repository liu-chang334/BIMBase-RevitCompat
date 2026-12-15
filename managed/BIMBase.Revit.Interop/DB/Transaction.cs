using System;
using System.Threading;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <summary>
/// 在 BIMBase 主线程上用 using 管理一次命令事务。长度单位为英尺，所有 Id 只在本次会话有效。
/// </summary>
public sealed class Transaction : IDisposable
{
    private readonly int _threadId = Environment.CurrentManagedThreadId;
    private ulong _session;
    private Exception? _writeFailure;

    /// <summary>本次事务绑定的工程文档。文档和创建入口共用当前会话。</summary>
    public Document Document { get; }

    /// <summary>从当前可编辑工程打开独占会话。即使取消、切换工程或调用失败，也要在同一线程释放。</summary>
    public static Transaction Start(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
            throw new ArgumentException("事务名不能为空。", nameof(name));
        if (name.IndexOf('\0') >= 0)
            throw new ArgumentException("事务名不能包含空字符。", nameof(name));
        return new Transaction(name);
    }

    private Transaction(string name)
    {
        NativeMethods.Check(NativeMethods.Begin(NativeMethods.AbiVersion, name, out _session, out int levelCount,
                                               out int familySymbolCount));
        try
        {
            Document = new Document(this, levelCount, familySymbolCount);
        }
        catch (Exception error)
        {
            try { Dispose(); }
            catch (Exception closeError) { throw new AggregateException(error, closeError); }
            throw;
        }
    }

    internal ulong Session
    {
        get
        {
            if (_session == 0)
                throw new ObjectDisposedException(nameof(Transaction));
            if (_threadId != Environment.CurrentManagedThreadId)
                throw new InvalidOperationException("请在启动事务的 BIMBase 主线程上调用。");
            return _session;
        }
    }

    // 原插件可能吞掉建模异常后继续 Commit。托管侧在进入原生层前拒绝的写入也必须阻止提交。
    internal void Write(Func<ulong, int> operation)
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

    /// <summary>提交全部暂存操作。空事务也可成功。首次写入异常会阻止提交。</summary>
    public void Commit() => Write(NativeMethods.Commit);

    /// <summary>丢弃尚未提交的操作。无法确认回滚时检查 InteropException.RollbackUnconfirmed。</summary>
    public void RollBack() => NativeMethods.Check(NativeMethods.RollBack(Session));

    // br_close 丢弃待写入的构件。终结器线程无法操作宿主会话。
    public void Dispose()
    {
        if (_session == 0)
            return;
        NativeMethods.Check(NativeMethods.Close(Session));
        _session = 0;
    }
}
