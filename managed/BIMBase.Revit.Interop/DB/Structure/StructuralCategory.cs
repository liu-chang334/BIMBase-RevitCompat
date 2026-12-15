using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB.Structure;

/// <summary>原生截面选型类别。数值由本库 C ABI 约定，不能直接转为 Revit BuiltInCategory。</summary>
public enum StructuralCategory : int
{
    /// <summary>结构柱使用的截面类别。</summary>
    Columns = NativeMethods.Columns,

    /// <summary>梁和支撑共用的结构框架截面类别。</summary>
    Framing = NativeMethods.Framing
}
