/**
 * @file ProjectCatalog.h
 * @brief 结构楼层与截面目录，集中处理 KIT 项目和业务键的转换。
 */
#pragma once
#include "model/MemberDraft.h"
#include "kit/BimBaseSdk.h"

namespace br::kit {

/**
 * @brief 将原生业务键复制为可跨 C 接口传递的值。
 * @param[in] key 工程中的原生数据键。
 * @return 保留类 ID 和数据 ID 的 BR_Key。
 */
inline BR_Key toBusinessKey(BPDataKeyCR key) { return {key.getClassId(), key.getDataId().getValue()}; }

/// @brief 会话内的族类型，按 Revit FamilySymbol 组织选型信息并关联 BIMBase 标准截面。
struct FamilySymbolRecord {
    BR_Id id, familyId;  ///< 类型 ID 和族分组 ID，创建构件时使用前者。
    int category;  ///< BR_COLUMNS 或 BR_FRAMING。
    BPDataKey sectionKey;  ///< 关联 BIMBase 原生的 PBStandardSectionProfile 截面对象
    std::string sectionGuid;  ///< 用于在提交时核对工程中的截面身份。
    std::wstring familyName, name;
    double widthMm, heightMm;  ///< 截面包围盒尺寸，单位为毫米。
};

/// @brief 用于解析和绑定梁、柱及支撑截面的 KIT 标准截面类型。
using SectionProfile = PBBimCoreModel::PBStandardSectionProfile;
using SectionProfilePtr = PBBimCoreModel::PBStandardSectionProfilePtr;

/// @brief 返回当前可编辑工程，或按会话句柄复核当前工程。
BPProjectR requireEditableProject();
BPProjectR requireActiveProject(const BPProjectHandle &handle);

/// @brief 读取结构楼层边界。仅操作统一标高时允许工程尚无活动结构楼层表。
std::vector<model::LevelRecord> readLevels(bool allowMissingList);

/// @brief 重新枚举并复核原楼层快照，返回按高程排列的 KIT 楼层。
std::vector<PBStoreyPtr> verifiedStoreys(const std::vector<model::LevelRecord> &levels);

/**
 * @brief 把工程标准截面整理成会话共享的族类型目录，供柱、梁和支撑选型。
 * @param[in] project 提供标准截面的 BIMBase 工程，读取过程不修改工程。
 * @return 按业务键去重后，每个有效截面各生成一条柱类型和一条框架类型。
 * @details 同一类别中截面类型名相同的条目共享族 ID。各条目保留原始截面键、
 *          GUID 和毫米尺寸，供 resolveSectionProfile() 在提交时复核。构件只保存类型下标。
 * @throws std::runtime_error 无法读取工程中的标准截面数据。
 */
std::deque<FamilySymbolRecord> readFamilySymbols(BPProjectR project);

/**
 * @brief 按业务键重新读取选中的工程截面，防止提交时引用已被替换或修改的记录。
 * @param[in] project 类型目录所属的工程。
 * @param[in] familySymbol 含有效截面键、GUID 和包围盒尺寸的已有类型记录。
 * @return 身份和尺寸均与快照相符的标准截面。
 * @throws std::runtime_error 截面不存在、GUID 不符或尺寸变化超过容差。
 */
SectionProfilePtr resolveSectionProfile(BPProjectR project, const FamilySymbolRecord &familySymbol);

/**
 * @brief 在实际写入时查找或创建矩形标准截面，可供同尺寸构件复用。
 * @param[in] widthMm 截面宽度，正整数毫米。
 * @param[in] heightMm 截面高度，正整数毫米。
 * @return 已具有有效工程业务键的截面。
 * @throws std::runtime_error 尺寸不合法或 KIT 未能取得有效截面。
 */
SectionProfilePtr getOrCreateRectangularProfile(int widthMm, int heightMm);

}  // namespace br::kit
