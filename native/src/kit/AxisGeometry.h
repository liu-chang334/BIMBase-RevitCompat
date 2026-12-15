/**
 * @file AxisGeometry.h
 * @brief 梁与轴网共享的 KIT 几何转换。
 */
#pragma once
#include "model/MemberDraft.h"
#include "kit/BimBaseSdk.h"

namespace br::kit {

/// @brief 将已换算为毫米的绝对坐标传给 KIT。
inline GePoint3d toKitPoint(BR_Point point) { return GePoint3d::create(point.x, point.y, point.z); }

/**
 * @brief 按起点、弧上点、终点拟合水平圆弧，保留方向和优劣弧选择。
 * @param[in] start 起点（毫米）。
 * @param[in,out] end 终点（毫米），容差内的高程偏差归零到起点高程。
 * @param[in] through 弧上内点（毫米），不要求位于弧长中点。
 * @return 有向弧的半程点（毫米）。
 * @throws std::runtime_error 三点接近共线、圆弧不水平或 KIT 拟合失败。
 */
BR_Point horizontalArcMidpoint(BR_Point start, BR_Point &end, BR_Point through);

}  // namespace br::kit
