/**
 * @file GridStore.h
 * @brief 工程轴线快照、默认轴网模型写入及持久化校验。
 */
#pragma once
#include "model/GridDraft.h"
#include "kit/BimBaseSdk.h"

namespace br::kit {

/// @brief 仅在轴线写入成功后取得的工程业务键和对象 GUID。
struct GridIdentity {
    BPDataKey key{};
    std::string guid;
};

/// @brief 主轴号与包含分区、分号的显示名均参与占名检查。
struct StoredGrid {
    std::string guid;
    std::wstring name, showName;

    bool operator==(const StoredGrid &other) const {
        return guid == other.guid && name == other.name && showName == other.showName;
    }
};

/// @brief 全工程轴号目录及目标轴网模型的原始图形集合。只保存值，不跨调用持有 KIT 指针。
struct GridSnapshot {
    std::map<BPDataKey, StoredGrid> grids;
    PModelId modelId;
    BPDataKey modelKey;
    std::set<BPEntityId> graphics;
};

/// @brief 复核工程中已存在的轴网模型，读取轴线业务记录和图形 ID，不初始化新模型。
GridSnapshot readGridSnapshot(BPProjectR project);

/// @brief 写前或撤销后核对原模型、轴号目录和图形集合。
void verifyGridSnapshot(BPProjectR project, const GridSnapshot &original);

/**
 * @brief 将本批轴线写入工程默认轴网模型，交由外层撤销组统一提交或恢复。
 * @param[in] project 当前可写工程。
 * @param[in] original 暂存第一根轴线时的快照。
 * @param[in] drafts 毫米坐标的待写轴线及其最终轴号。
 * @param[out] writeAttempted 即将访问可能初始化默认模型的 KIT 接口时置为 true。
 * @return 与草稿顺序对应的原生身份。
 * @throws std::runtime_error 模型或目录变化、设置几何或写入失败、新身份无效。
 */
std::vector<GridIdentity> insertGrids(BPProjectR project, const GridSnapshot &original,
                                      const std::vector<model::GridDraft> &drafts, bool &writeAttempted);

/// @brief KIT 完成事务通知后，校验新增记录、主轴号、有向基线和目标模型图形绑定。
void verifyInsertedGrids(BPProjectR project, const GridSnapshot &original, const std::vector<model::GridDraft> &drafts,
                         const std::vector<GridIdentity> &identities);

/// @brief 按键和 GUID 从工程重新取得轴线名称和绝对坐标基线，已删除或被替换时失败。
model::GridDraft readGrid(BPProjectR project, const GridIdentity &identity);

}  // namespace br::kit
