using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB.Structure;

/// <summary>原生截面类别。数值属于本库的 C ABI，不能直接强转为 Revit BuiltInCategory。</summary>
public enum StructuralCategory : int { Columns = NativeMethods.Columns, Framing = NativeMethods.Framing }
