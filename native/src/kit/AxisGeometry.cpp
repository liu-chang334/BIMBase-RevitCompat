/**
 * @file AxisGeometry.cpp
 * @brief 梁和轴网共用的 KIT 三点拟圆与有向弧半程点计算。
 */
#include "kit/AxisGeometry.h"
#include "core/Validation.h"

namespace br::kit {

BR_Point horizontalArcMidpoint(BR_Point start, BR_Point &end, BR_Point through) {
    require(std::abs(end.z - start.z) <= model::kGeometryToleranceMm && std::abs(through.z - start.z) <= model::kGeometryToleranceMm,
            "Only horizontal circular arcs are supported.");
    // 先消除容差内的高程噪声，避免大半径圆弧拟合时放大偏差。
    end.z = through.z = start.z;
    const double dx = end.x - start.x, dy = end.y - start.y;
    const double chord = std::hypot(dx, dy);
    require(std::isfinite(chord) && chord > model::kGeometryToleranceMm, "Invalid arc chord.");
    const double height = (through.y - start.y) * (dx / chord) - (through.x - start.x) * (dy / chord);
    require(std::isfinite(height) && std::abs(height) > model::kGeometryToleranceMm, "Coincident or collinear arc points.");

    GeEllipse3d arc{};
    require(arc.setByPointsOnEllipse(toKitPoint(start), toKitPoint(through), toKitPoint(end)) && arc.isValidNum() &&
                arc.isValidGeom() && arc.isCircle(),
            "KIT could not construct a circular axis.");
    const auto mid = arc.getPointByProportPara(0.5);
    require(mid.isValidNum() && std::abs(mid.z - start.z) <= model::kGeometryToleranceMm, "Invalid arc midpoint.");
    return {mid.x, mid.y, start.z};
}

}  // namespace br::kit
