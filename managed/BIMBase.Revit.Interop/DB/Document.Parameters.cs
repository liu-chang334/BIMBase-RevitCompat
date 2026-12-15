using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

public sealed partial class Document
{
    /// <summary>柱支持 BaseLevel 和 TopLevel，斜撑支持 ReferenceLevel。level 是标高 ID。</summary>
    public void SetLevel(long instance, StructuralParameter parameter, long level) =>
        Transaction.Write(session => NativeMethods.SetLevel(session, instance, parameter, level));

    /// <summary>按英尺设置柱的 BaseOffset 或 TopOffset。</summary>
    public void SetOffset(long instance, StructuralParameter parameter, double feet) =>
        Transaction.Write(session => NativeMethods.SetOffset(session, instance, parameter, feet));

    /// <summary>设置本事务暂存构件的材料。未设置时随楼层。</summary>
    public void SetMaterial(long instance, StructuralMaterial material) =>
        Transaction.Write(session => NativeMethods.SetMaterial(session, instance, material));
}
