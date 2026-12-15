using System;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.Exceptions;

/// <summary>封装原生调用返回的失败状态及当前线程的诊断信息。</summary>
public sealed class InteropException : InvalidOperationException
{
    /// <summary>保留原生状态码，并将诊断文本作为异常消息。</summary>
    /// <param name="status">原生 C 接口返回的非零状态码。</param>
    /// <param name="message">由托管层复制的原生诊断，或缺少诊断时生成的提示。</param>
    internal InteropException(int status, string message) : base(message) => Status = status;

    /// <summary>原生状态码，1 表示调用失败，2 表示无法确认回滚。</summary>
    public int Status { get; }

    /// <summary>指示原生层无法确认工程已恢复。此时应先检查工程，再决定是否重试。</summary>
    public bool RollbackUnconfirmed => Status == NativeMethods.RollbackUnconfirmed;
}
