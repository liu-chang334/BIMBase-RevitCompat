/**
 * @file DatumStore.h
 * @brief 统一标高的工程快照与持久化接口，隔离 KIT 标高管理器缓存。
 */
#pragma once
#include "model/DatumLevel.h"
#include "kit/BimBaseSdk.h"

namespace br::kit {

/// @brief 工程统一标高的持久属性，配合业务键识别替换、改名或移动。
struct StoredDatum {
    std::string guid;
    std::wstring name;
    double elevationMm;

    bool operator==(const StoredDatum &other) const {
        return guid == other.guid && name == other.name && elevationMm == other.elevationMm;
    }
};

/// @brief 按工程业务键保存全部统一标高，不使用管理器按高程去重后的结果。
using DatumSnapshot = std::map<BPDataKey, StoredDatum>;

/// @brief 从指定工程读取统一标高，不持有跨调用的 KIT 对象指针。
DatumSnapshot readDatumSnapshot(BPProjectR project);

/// @brief 在写入前确认原标高集合未被替换、增删或修改。
void verifyDatumSnapshot(BPProjectR project, const DatumSnapshot &original);

/**
 * @brief 仅写入目录中原快照之后的暂存标高，按新业务键和 GUID 回读验证。
 * @pre 已复核工程和原始快照，处于本次事务的撤销组内。
 * @param[in] project 活动工程。
 * @param[in] original 事务开始时的工程快照。
 * @param[in] datums 会话目录，前段为已有标高，后段为待创建标高。
 * @param[out] writeAttempted 第一次调用写接口前置为 true，后续发生异常时须恢复缓存。
 * @throws std::runtime_error 名称或高程冲突、写入失败、缓存与持久化结果不符。
 */
void insertDatums(BPProjectR project, const DatumSnapshot &original, const std::vector<model::DatumLevel> &datums,
                  bool &writeAttempted);

/// @brief 撤销后刷新 KIT 单例缓存并核对工程快照。失败时调用方必须报告回滚未确认。
void verifyDatumRollback(BPProjectR project, const DatumSnapshot &original, const std::vector<model::DatumLevel> &datums);

}  // namespace br::kit
