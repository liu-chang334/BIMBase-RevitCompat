/**
 * @file MemberStore.h
 * @brief BIMBase 构件的查询、写入、删除和身份复核。
 */
#pragma once
#include "kit/ProjectCatalog.h"
#include "model/BraceLayout.h"

namespace br::kit {

/// @brief 写入成功后由 KIT 分配的业务键和 GUID，和提交前的草稿分开保存。
struct MemberIdentity {
    BPDataKey key{};
    std::string guid;
};

/// @brief 按业务键重新读取构件，检查 GUID 后返回公共业务键。
BR_Key verifiedInstanceKey(BPProjectR project, const MemberIdentity &identity);

/// @brief 既有构件的身份、几何和管理标记，用于比较预览与提交时的工程状态。
struct MemberSnapshot {
    std::string guid;
    model::MemberAxis axis;
    bool arc, independent, marked;
    BR_Point arcMidpoint{};  ///< 防止端点相同的弧梁在预览后改变弯曲方向或弧度。

    /**
     * @brief 比较构件身份、轴线、弧线标志、支撑归属和框架标记。
     * @param[in] other 同一业务键在另一次读取时生成的快照。
     * @return 所有记录的属性均相同则返回 true。
     */
    bool operator==(const MemberSnapshot &other) const {
        return guid == other.guid && axis == other.axis && arc == other.arc && arcMidpoint.x == other.arcMidpoint.x &&
               arcMidpoint.y == other.arcMidpoint.y && arcMidpoint.z == other.arcMidpoint.z && independent == other.independent &&
               marked == other.marked;
    }
};

/// @brief 以业务键索引的梁、柱和支撑快照。
using MemberInventory = std::map<BPDataKey, MemberSnapshot>;

/**
 * @brief 枚举工程中的结构柱、梁和支撑，记录轴线、所属楼层、身份及可管理范围。
 * @param[in] project 要读取的活动工程。
 * @param[in] levels 会话标高目录，用楼层 GUID 匹配，必要时按唯一楼层号匹配。
 * @return 按业务键索引的构件快照，未能匹配楼层的构件保留 SIZE_MAX 下标。
 * @throws std::runtime_error 无法枚举构件或读取有效的业务对象及其坐标。
 */
MemberInventory readMemberInventory(BPProjectR project, const std::vector<model::LevelRecord> &levels);

/**
 * @brief 核对目标身份和操作范围后逐个删除构件，并检查其余快照构件仍存在。
 * @param[in,out] project 当前写入事务组中的工程。
 * @param[in] all 删除前的工程快照，用于复核 GUID 和检查连带删除。
 * @param[in] keys 按实际删除顺序排列的业务键，必须来自 all。
 * @param[in] rebuild 为 true 时仅删除带有效重建标记的构件，否则仅删除独立支撑。
 * @throws std::runtime_error 身份或标记不符、涉及桁架支撑、删除失败或波及其他构件。
 */
void removeMembers(BPProjectR project, const MemberInventory &all, const std::vector<BPDataKey> &keys, bool rebuild);

/**
 * @brief 按支撑、梁、柱的顺序移除上次生成且仍带有效标记的框架构件。
 * @param[in,out] project 接收框架替换操作的工程。
 * @param[in] inventory 已在提交阶段复核的原始构件快照。
 * @see removeMembers()
 */
void removeGeneratedFrame(BPProjectR project, const MemberInventory &inventory);

/// @brief 将已换算为毫米的坐标传给 KIT。
inline GePoint3d toKitPoint(BR_Point point) { return GePoint3d::create(point.x, point.y, point.z); }

/// @brief 按三点拟合水平圆弧并保存规范半程点。
void fitHorizontalBeamArc(model::MemberDraft &member, BR_Point through);

/**
 * @brief 按构件类型创建原生柱、梁或支撑，写入楼层后回读校验几何、截面和材料。
 * @param[in,out] project 接收新构件的工程。
 * @param[in] storey 构件所属的结构楼层。
 * @param[in] profile 已解析的工程标准截面。
 * @param[in] member 构件类型、毫米端点和材料。
 * @param[in] markForReplacement 为 true 时保存与 GUID 匹配的框架重建标记。
 * @return 已写入并校验的构件业务键及 GUID。
 * @throws std::invalid_argument 构件类型不受支持。
 * @throws std::runtime_error 写入失败或回读结果与输入不符。
 */
MemberIdentity insertMember(BPProjectR project, PBStorey &storey, const SectionProfilePtr &profile, const model::MemberDraft &member,
                            bool markForReplacement);

/**
 * @brief 更新独立支撑的截面或材料，回读确认定位和已有框架标记得到保留。
 * @param[in,out] project 支撑所在的当前工程。
 * @param[in] key 目标支撑的业务键。
 * @param[in] profile 新截面，空指针表示保留现有截面。
 * @param[in] material 新材料枚举值，-1 表示保留原材料。
 * @throws std::runtime_error 目标已失效、属于桁架，或写入、回读校验失败。
 */
void updateBrace(BPProjectR project, BPDataKeyCR key, const SectionProfilePtr &profile, int material);

/**
 * @brief 核对框架重建标记，避免把仅复制了标记的其他构件当成原构件。
 * @param[in] object 要检查的工程对象。
 * @return 重建属性为字符串且与当前对象的非空 GUID 相同则返回 true。
 */
bool isGeneratedFrameMember(const PBObject &object);

/**
 * @brief 判断支撑是否可脱离桁架单独管理。
 * @param[in] brace 要查询桁架关联的原生支撑。
 * @return 未取得关联桁架对象时返回 true，否则返回 false。
 */
bool isIndependentBrace(PBBim::PBBimStruct::PBStructBrace &brace);

}  // namespace br::kit
