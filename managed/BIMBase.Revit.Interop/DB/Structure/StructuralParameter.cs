namespace BIMBase.Structure.DB.Structure;

/// <summary>支持的五个 Revit 2027 内置参数编号，按有符号 64 位整数传递。</summary>
public enum StructuralParameter : long
{
    BaseLevel = -1001350,
    TopLevel = -1001351,
    BaseOffset = -1001357,
    TopOffset = -1001358,
    ReferenceLevel = -1001383
}
