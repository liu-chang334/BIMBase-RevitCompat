using System;

namespace BIMBase.Revit.ApiTests;

/// <summary>将同步静态方法登记为 BRT 用例。宿主只读取构造参数，不需要引用用例 DLL。</summary>
[AttributeUsage(AttributeTargets.Method, Inherited = false)]
public sealed class ApiTestAttribute : Attribute
{
    /// <summary>跨编译保持不变的唯一标识，BRR 按此标识查找新方法。</summary>
    public string Id { get; }

    /// <summary>管理器中显示的用例名称。</summary>
    public string Title { get; }

    /// <summary>标记一个无参或只接收 Action&lt;string&gt; 日志回调的 public static void 方法。</summary>
    public ApiTestAttribute(string id, string title) => (Id, Title) = (id, title);
}
