// net48 缺少生成器识别的特性。仅补充声明所需的元数据，方法实现由 SDK 的源生成器产生。
namespace System.Runtime.InteropServices;

[AttributeUsage(AttributeTargets.Method, Inherited = false)]
internal sealed class LibraryImportAttribute : Attribute
{
    public LibraryImportAttribute(string libraryName) => LibraryName = libraryName;
    public string LibraryName { get; }
    public string? EntryPoint { get; set; }
}
