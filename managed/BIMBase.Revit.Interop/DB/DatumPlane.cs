namespace BIMBase.Structure.DB;

/// <summary>工程定位基准的公共类型。轴线通过模型基线表达其位置和方向。</summary>
public abstract class DatumPlane : Element
{
    /// <summary>将基准绑定到创建它的文档及会话。</summary>
    /// <param name="document">所属工程文档。</param>
    /// <param name="id">原生会话分配给该基准的标识。</param>
    internal DatumPlane(Document document, long id) : base(document, id) { }
}
