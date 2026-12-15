using System;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <summary>当前工程会话中的统一标高或结构楼层边界，构件放置时需能定位到唯一的结构边界。</summary>
/// <param name="Id">当前会话内的标高 ID。</param>
/// <param name="Elevation">标高的绝对高程，单位为英尺。</param>
public sealed record Level(long Id, double Elevation)
{
    /// <summary>按工程绝对高程暂存一个统一标高。事务提交时写入 BIMBase，不创建结构楼层或视图。</summary>
    /// <param name="document">由当前 BIMBase 主线程事务提供的工程文档。</param>
    /// <param name="elevation">相对于工程坐标原点的高程，单位为英尺，允许零和负值。</param>
    /// <returns>新标高的会话快照。可在同一事务中引用，跨事务需重新读取文档目录。</returns>
    /// <remarks>名称由兼容层自动分配。与任一已有或暂存统一标高相差不超过 0.03 毫米时拒绝创建。</remarks>
    /// <exception cref="ArgumentNullException">文档为空。</exception>
    /// <exception cref="ArgumentOutOfRangeException">高程为非数值或无穷大。</exception>
    /// <exception cref="ObjectDisposedException">文档所属事务已释放。</exception>
    /// <exception cref="InvalidOperationException">未在事务所属线程调用，或事务已有写入失败。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">高程冲突、换算溢出、工程切换或会话不可写。</exception>
    public static Level Create(Document document, double elevation)
    {
        if (document is null)
            throw new ArgumentNullException(nameof(document));

        Level? created = null;
        document.Transaction.Write(session =>
        {
            if (double.IsNaN(elevation) || double.IsInfinity(elevation))
                throw new ArgumentOutOfRangeException(nameof(elevation), "标高高程必须是有限值。");

            int status = NativeMethods.CreateLevel(session, elevation, out var data);
            if (status == NativeMethods.Ok)
                created = document.RegisterLevel(data);
            return status;
        });
        return created!;
    }

    /// <summary>将标高目录条目隐式转换为放置参数。</summary>
    /// <param name="info">从文档目录或楼层边界取得的标高快照。</param>
    /// <returns>保留原 ID 和绝对高程的标高对象。</returns>
    public static implicit operator Level(LevelInfo info) => new(info.Id, info.Elevation);
}
