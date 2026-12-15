namespace System.Runtime.InteropServices;

/// <summary>为 net48 补充原生导入特性的元数据，分部方法的实现由 SDK 源生成器提供。</summary>
[AttributeUsage(AttributeTargets.Method, Inherited = false)]
internal sealed class LibraryImportAttribute : Attribute
{
    /// <summary>指定分部方法调用的原生动态库。</summary>
    /// <param name="libraryName">由运行时加载的原生 DLL 名称。</param>
    public LibraryImportAttribute(string libraryName) => LibraryName = libraryName;

    /// <summary>声明方法入口所在的原生动态库名称。</summary>
    public string LibraryName { get; }

    /// <summary>原生导出函数名。未指定时使用托管方法名。</summary>
    public string? EntryPoint { get; set; }
}
