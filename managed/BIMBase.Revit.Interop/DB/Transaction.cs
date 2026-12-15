using System;
using System.Threading;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <summary>管理一次建模命令的独占会话。请在 BIMBase 主线程上用 <c>using</c> 确保会话释放。</summary>
public sealed class Transaction : IDisposable
{
    /// <summary>启动事务的托管线程 ID，用于阻止跨线程访问原生会话。</summary>
    private readonly int _threadId = Environment.CurrentManagedThreadId;

    /// <summary>原生层分配的不透明会话句柄，成功关闭后清零。</summary>
    private ulong _session;

    /// <summary>首次写入异常。即使上层捕获异常，后续写入和提交也会被阻止。</summary>
    private Exception? _writeFailure;

    /// <summary>本次事务绑定的工程文档。文档和创建入口共用当前会话。</summary>
    public Document Document { get; }

    /// <summary>为当前可编辑的 BIMBase 工程开启独占事务，并读取标高和类型目录。</summary>
    /// <param name="name">提交时用于撤销组的名称，不能全为空白或包含空字符。</param>
    /// <returns>已绑定工程的事务，应在原线程释放。</returns>
    /// <exception cref="ArgumentException">事务名为空、全为空白或包含空字符。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">原生会话或初始目录无法打开，例如已有其他活动会话。</exception>
    public static Transaction Start(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
            throw new ArgumentException("事务名不能为空。", nameof(name));
        if (name.IndexOf('\0') >= 0)
            throw new ArgumentException("事务名不能包含空字符。", nameof(name));
        return new Transaction(name);
    }

    /// <summary>创建原生会话并初始化文档。初始化失败时尝试关闭已打开的会话。</summary>
    /// <param name="name">已通过托管校验的事务名称。</param>
    private Transaction(string name)
    {
        // 会话句柄和两个初始目录的条目数来自同一次调用。
        NativeMethods.Check(NativeMethods.Begin(NativeMethods.AbiVersion, name, out _session, out int levelCount,
                                               out int familySymbolCount));
        try
        {
            Document = new Document(this, levelCount, familySymbolCount);
        }
        catch (Exception error)
        {
            // 若关闭也失败，保留文档初始化与会话清理两处诊断。
            try { Dispose(); }
            catch (Exception closeError) { throw new AggregateException(error, closeError); }
            throw;
        }
    }

    /// <summary>取得当前线程可用的原生会话句柄。</summary>
    /// <exception cref="ObjectDisposedException">会话已关闭。</exception>
    /// <exception cref="InvalidOperationException">调用线程与启动事务的线程不同。</exception>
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

    /// <summary>执行一次写入或提交。托管参数校验和原生写入的首次失败都会阻止继续提交。</summary>
    /// <param name="operation">接收当前会话句柄并返回原生状态码的操作。</param>
    /// <exception cref="InvalidOperationException">已有写入失败或调用线程不符合要求。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">原生操作返回失败状态。</exception>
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
            // 只记录最早的失败，以便后续提交仍能报告原始原因。
            Interlocked.CompareExchange(ref _writeFailure, error, null);
            throw;
        }
    }

    /// <summary>复核并提交全部暂存操作。普通空事务也可提交，提交后仍需释放会话。</summary>
    /// <exception cref="InvalidOperationException">此前的写入已经失败。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">提交失败。若无法确认回滚，应先检查工程。</exception>
    public void Commit() => Write(NativeMethods.Commit);

    /// <summary>放弃未提交的操作。即使已经发生写入异常，仍可请求回滚。</summary>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">事务已结束或无法确认工程已恢复。</exception>
    public void RollBack() => NativeMethods.Check(NativeMethods.RollBack(Session));

    /// <summary>在原线程关闭会话，丢弃未提交的草稿。成功关闭后重复调用无操作。</summary>
    public void Dispose()
    {
        if (_session == 0)
            return;
        NativeMethods.Check(NativeMethods.Close(Session));
        _session = 0;
    }
}
