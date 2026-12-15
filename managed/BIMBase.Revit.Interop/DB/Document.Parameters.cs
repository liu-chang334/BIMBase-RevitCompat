using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Interop;

namespace BIMBase.Structure.DB;

/// <remarks>参数操作仅修改当前事务中的构件草稿，提交时统一写入。</remarks>
public sealed partial class Document
{
    /// <summary>设置柱端约束或支撑参考标高，支撑两端的绝对坐标保持不变。</summary>
    /// <param name="instance">暂存柱或支撑的临时实例 ID。</param>
    /// <param name="parameter">柱用 BaseLevel 或 TopLevel，支撑用 ReferenceLevel。</param>
    /// <param name="level">当前会话中目标标高的 ID。</param>
    public void SetLevel(long instance, StructuralParameter parameter, long level) =>
        Transaction.Write(session => NativeMethods.SetLevel(session, instance, parameter, level));

    /// <summary>按对应标高设置柱端竖向偏移，提交时计算柱端绝对高程。</summary>
    /// <param name="instance">本事务中暂存柱的临时实例 ID。</param>
    /// <param name="parameter">柱底使用 BaseOffset，柱顶使用 TopOffset。</param>
    /// <param name="feet">相对标高的有符号偏移量，单位为英尺。</param>
    public void SetOffset(long instance, StructuralParameter parameter, double feet) =>
        Transaction.Write(session => NativeMethods.SetOffset(session, instance, parameter, feet));

    /// <summary>为暂存构件指定材料，提交时写入并复核材料关系。</summary>
    /// <param name="instance">本事务中柱、梁或支撑的临时实例 ID。</param>
    /// <param name="material">混凝土或钢材等级，使用 FollowStorey 时随楼层。</param>
    public void SetMaterial(long instance, StructuralMaterial material) =>
        Transaction.Write(session => NativeMethods.SetMaterial(session, instance, material));
}
