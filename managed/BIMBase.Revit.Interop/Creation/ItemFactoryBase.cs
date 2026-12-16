using System;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.Creation;

/// <summary>与当前工程事务绑定的创建工厂基类。通过 <see cref="DB.Document.Create"/> 访问。</summary>
public class ItemFactoryBase
{
    /// <summary>提供当前会话、标高和类型目录的文档。</summary>
    private protected readonly DB.Document _document;

    /// <summary>将工厂绑定到文档已有的事务。</summary>
    /// <param name="document">本次建模操作所属的工程文档。</param>
    internal ItemFactoryBase(DB.Document document) => _document = document;

    /// <summary>在参考标高上按点暂存竖直结构柱，默认由本层层底延伸至层顶。</summary>
    /// <param name="location">工程平面位置，单位为英尺。Z 传 0 或参考标高的绝对高程，偏移另设。</param>
    /// <param name="symbol">本事务中已登记的结构柱类型，可使用临时矩形类型。</param>
    /// <param name="level">结构楼层边界或与其唯一匹配的统一标高。共用边界默认作为上层层底。</param>
    /// <param name="structuralType">仅支持 <see cref="StructuralType.Column"/>。</param>
    /// <returns>包含本次插入点、类型、参考标高和临时实例 ID 的快照。</returns>
    /// <remarks>
    /// 若先传独立层顶，须在提交前用 <see cref="DB.Document.SetLevel"/> 指定相邻层底。
    /// 可用实例 ID 重设底顶约束及偏移。提交成功后、事务释放前可查询实例业务键。
    /// </remarks>
    /// <exception cref="ArgumentNullException">族类型或标高为空。</exception>
    /// <exception cref="ArgumentException">坐标非有限，类型未激活、类别不符，或类型及标高不属于当前文档。</exception>
    /// <exception cref="ArgumentOutOfRangeException">结构用途不是结构柱。</exception>
    /// <exception cref="ObjectDisposedException">所属事务已经释放。</exception>
    /// <exception cref="InvalidOperationException">调用线程不符或事务已有写入失败。</exception>
    /// <exception cref="BIMBase.Structure.Exceptions.InteropException">标高无法匹配、点高程不符、换算溢出或原生会话不可写。</exception>
    public FamilyInstance NewFamilyInstance(Point3 location, FamilySymbol symbol, Level level, StructuralType structuralType)
    {
        long instance = 0;
        _document.Transaction.Write(session =>
        {
            location.CheckFinite(nameof(location));
            _document.ValidatePlacement(symbol, level, StructuralCategory.Columns);
            if (structuralType != StructuralType.Column)
                throw new ArgumentOutOfRangeException(nameof(structuralType), "点式放置只支持竖直结构柱。");

            return NativeMethods.NewFamilyInstanceAtPoint(session, location, symbol.Id, level.Id, structuralType, out instance);
        });
        return new FamilyInstance(instance, location, symbol, level, structuralType);
    }
}
