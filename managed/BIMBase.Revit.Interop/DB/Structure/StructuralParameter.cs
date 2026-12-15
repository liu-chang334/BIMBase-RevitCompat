namespace BIMBase.Structure.DB.Structure;

/// <summary>柱和支撑支持的 Revit 内置参数编号，按有符号 64 位整数传递。</summary>
public enum StructuralParameter : long
{
    /// <summary>柱底约束的标高 ID。</summary>
    BaseLevel = -1001350,

    /// <summary>柱顶约束的标高 ID。</summary>
    TopLevel = -1001351,

    /// <summary>柱底相对底标高的竖向偏移量，单位为英尺。</summary>
    BaseOffset = -1001357,

    /// <summary>柱顶相对顶标高的竖向偏移量，单位为英尺。</summary>
    TopOffset = -1001358,

    /// <summary>支撑使用的参考标高 ID。修改时两端绝对坐标保持不变。</summary>
    ReferenceLevel = -1001383
}
