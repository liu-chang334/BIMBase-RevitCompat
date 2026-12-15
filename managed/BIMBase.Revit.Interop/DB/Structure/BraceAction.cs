namespace BIMBase.Structure.DB.Structure;

/// <summary>工程内独立支撑的批量操作。桁架所属支撑不参与修改或删除。</summary>
public enum BraceAction
{
    /// <summary>在符合布置条件的跨内补齐缺失的支撑。</summary>
    Add,

    /// <summary>批量修改独立支撑的截面或材料。</summary>
    Edit,

    /// <summary>删除工程内全部独立支撑，包括手工创建的支撑。</summary>
    DeleteAll,

    /// <summary>只删除可确认为内部跨的独立支撑，保留外围和归属不明的支撑。</summary>
    KeepPerimeter
}
