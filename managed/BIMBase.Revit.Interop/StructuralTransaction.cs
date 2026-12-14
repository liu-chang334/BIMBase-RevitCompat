using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;

namespace BIMBase.Revit.Interop;

public enum StructuralKind : int { Beam = 1, Brace = 2, Column = 3 }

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

public sealed record SymbolInfo(long Id, long FamilyId, BusinessKey Section, string FamilyName, string Name, string CategoryName)
{
    // 工程中的标准截面已可用于建模。
    public bool IsActive => true;
}

public sealed class InteropException : InvalidOperationException
{
    internal InteropException(int status, string message) : base(message) => Status = status;

    public int Status { get; }
    public bool RollbackUnconfirmed => Status == NativeMethods.RollbackUnconfirmed;
}

/// <summary>
/// 在 BIMBase 主线程上用 using 管理一次命令事务。长度单位为英尺，所有 Id 只在本次会话有效。
/// </summary>
public sealed class StructuralTransaction : IDisposable
{
    private readonly int _threadId = Environment.CurrentManagedThreadId;
    private ulong _session;
    private Exception? _writeFailure;

    public IReadOnlyList<LevelInfo> Levels { get; }
    public IReadOnlyList<SymbolInfo> Symbols { get; }

    public static StructuralTransaction Start(string name)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(name);
        if (name.Contains('\0'))
            throw new ArgumentException("事务名不能包含空字符。", nameof(name));
        return new StructuralTransaction(name);
    }

    private StructuralTransaction(string name)
    {
        NativeMethods.Check(NativeMethods.Begin(NativeMethods.AbiVersion, name, out _session, out int levelCount, out int symbolCount));
        try
        {
            var levels = new LevelInfo[levelCount];
            for (int i = 0; i < levels.Length; ++i)
                NativeMethods.Check(NativeMethods.Level(_session, i, out levels[i]));
            Levels = Array.AsReadOnly(levels);

            var symbols = new SymbolInfo[symbolCount];
            for (int i = 0; i < symbols.Length; ++i)
            {
                NativeMethods.Check(NativeMethods.GetSymbol(_session, i, out var symbol));
                string category = symbol.Category switch
                {
                    NativeMethods.Columns => "Structural Columns",
                    NativeMethods.Framing => "Structural Framing",
                    _ => throw new InvalidOperationException($"未知的结构类别 {symbol.Category}。")
                };
                symbols[i] = new SymbolInfo(symbol.Id, symbol.FamilyId, symbol.Section,
                    Marshal.PtrToStringUni(symbol.FamilyName) ?? string.Empty,
                    Marshal.PtrToStringUni(symbol.Name) ?? string.Empty, category);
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
            ObjectDisposedException.ThrowIf(_session == 0, this);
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

    public long NewColumn(Point3 point, long symbol, long level)
    {
        long instance = 0;
        Write(session => NativeMethods.NewColumn(session, point, symbol, level, out instance));
        return instance;
    }

    public long NewFraming(Point3 start, Point3 end, long symbol, long level, StructuralKind kind)
    {
        long instance = 0;
        Write(session => NativeMethods.NewFraming(session, start, end, symbol, level, kind, out instance));
        return instance;
    }

    public void SetLevel(long instance, StructuralParameter parameter, long level) =>
        Write(session => NativeMethods.SetLevel(session, instance, parameter, level));

    public void SetOffset(long instance, StructuralParameter parameter, double feet) =>
        Write(session => NativeMethods.SetOffset(session, instance, parameter, feet));

    public void Commit() => Write(NativeMethods.Commit);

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
