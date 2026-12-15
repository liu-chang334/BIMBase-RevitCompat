/**
 * @file DatumLevel.h
 * @brief 工程统一标高的命名、重复检查与结构边界匹配。
 */
#pragma once
#include "model/MemberDraft.h"

namespace br::model {

/// @brief 独立于物理楼层的水平基准。既有值与暂存值使用同一套会话 ID。
struct DatumLevel {
    BR_Id id;
    double elevationMm;  ///< 与结构边界使用相同的工程 Z 基准。
    std::wstring name;  ///< 工程中的统一标高名称。
};

/**
 * @brief 按英尺高程拟定新标高，名称避开工程和本次事务中已使用的名称。
 * @throws std::runtime_error 高程无法换算为有限毫米值，或与已有统一标高冲突。
 */
DatumLevel planDatumLevel(const std::vector<DatumLevel> &datums, BR_Id id, double elevationFeet);

/// @brief 仅允许等高且唯一的结构边界承接构件约束，不按最近层猜测归属。
size_t structuralBoundaryIndex(const std::vector<LevelRecord> &levels, double elevationMm);

}  // namespace br::model
