using System;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.Exceptions;

public sealed class InteropException : InvalidOperationException
{
    internal InteropException(int status, string message) : base(message) => Status = status;

    public int Status { get; }
    public bool RollbackUnconfirmed => Status == NativeMethods.RollbackUnconfirmed;
}
