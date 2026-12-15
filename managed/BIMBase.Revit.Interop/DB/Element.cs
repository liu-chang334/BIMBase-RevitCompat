namespace BIMBase.Structure.DB;

/// <summary>与创建它的工程会话绑定的模型元素。事务释放后不能继续访问原生数据。</summary>
public abstract class Element
{
    /// <summary>为原生会话中已经登记的元素建立托管引用。</summary>
    /// <param name="document">提供所属工程和事务的文档。</param>
    /// <param name="id">当前会话分配的元素标识。</param>
    internal Element(Document document, long id)
    {
        Document = document;
        Id = id;
    }

    /// <summary>绑定当前元素的工程文档。</summary>
    internal Document Document { get; }

    /// <summary>仅在所属会话内使用的标识，与持久化后的工程业务键分开管理。</summary>
    internal long Id { get; }

    /// <summary>获取或设置元素的名称。命名规则由具体元素决定。</summary>
    /// <value>当前元素在工程中的可读名称。</value>
    public abstract string Name { get; set; }
}
