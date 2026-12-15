/**
 * @file BraceLayout.h
 * @brief 按楼层轴线布置和筛选直线支撑，不访问 BIMBase 工程。
 */
#pragma once
#include "bimbase_revit.h"
#include <vector>

namespace br::model {

/// @brief 参与支撑布置的直线构件，端点坐标使用 KIT 内部单位毫米。
struct MemberAxis {
    int kind;
    size_t storeyIndex;  ///< 结构楼层下标，用于隔离不同楼层上的同位置构件。
    BR_Point start, end;

    /**
     * @brief 精确比较两条有向轴线，供提交前的快照校验使用。
     * @param[in] other 待比较的轴线。
     * @return 构件类型、楼层和按原顺序记录的两端三维坐标全部相等时返回 true。
     */
    bool operator==(const MemberAxis &other) const {
        return kind == other.kind && storeyIndex == other.storeyIndex && start.x == other.start.x && start.y == other.start.y &&
               start.z == other.start.z && end.x == other.end.x && end.y == other.end.y && end.z == other.end.z;
    }
};

/**
 * @brief 逐层匹配梁端和柱顶，从柱底到对侧梁端规划缺少的直支撑。
 * @param[in] framing 已归层的柱、梁和已有支撑轴线，坐标单位为毫米。
 * @param[in] cross 为 true 时检查两个对角方向，为 false 时只补单斜撑。
 * @param[in] startMm 支撑低端的竖向偏移，单位为毫米。
 * @param[in] endMm 支撑高端的竖向偏移，单位为毫米。
 * @return 应新增的支撑轴线，已计入两端偏移，跳过柱匹配不唯一或已有支撑占用的位置。
 * @throws std::invalid_argument 偏移后高差无效或本批需新增超过 10000 根支撑。
 */
std::vector<MemberAxis> planMissingBraces(const std::vector<MemberAxis> &framing, bool cross, double startMm, double endMm);

/**
 * @brief 依据同层梁的平面连接关系识别位于内部跨线上的支撑。
 * @param[in] framing 直线构件集合，梁与支撑按楼层下标分组。
 * @return 可确认属于内部的支撑在原 framing 中的下标，调用方另行判断桁架归属。
 * @note 仅将两侧均有完整矩形跨的梁判为内部梁。支撑可跨整梁或从柱线连至唯一匹配的梁中点。
 */
std::vector<size_t> findInteriorBraceIndices(const std::vector<MemberAxis> &framing);

}  // namespace br::model
