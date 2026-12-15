/**
 * @file BeamGeometry.cpp
 * @brief 通过 KIT 三点拟圆，将弧上点转换为圆弧梁半程点。
 */
#include "kit/MemberStore.h"
#include "core/Validation.h"

namespace br::kit {

// Revit's third point selects the arc but need not be halfway along it.
void fitHorizontalBeamArc(model::MemberDraft &member, BR_Point through) {
    const auto &start = member.start;
    auto &end = member.end;
    require(std::abs(end.z - start.z) <= model::kGeometryToleranceMm && std::abs(through.z - start.z) <= model::kGeometryToleranceMm,
            "Only horizontal circular beam arcs are supported.");
    // Eliminate sub-tolerance noise before fitting a potentially large-radius arc.
    end.z = through.z = start.z;
    const double dx = end.x - start.x, dy = end.y - start.y;
    const double chord = std::hypot(dx, dy);
    require(chord > model::kGeometryToleranceMm, "Invalid beam arc chord.");
    const double height = (through.y - start.y) * (dx / chord) - (through.x - start.x) * (dy / chord);
    require(std::isfinite(height) && std::abs(height) > model::kGeometryToleranceMm, "Coincident or collinear beam arc points.");

    GeEllipse3d arc{};
    require(arc.setByPointsOnEllipse(toKitPoint(start), toKitPoint(through), toKitPoint(end)) && arc.isValidNum() &&
                arc.isValidGeom() && arc.isCircle(),
            "KIT could not construct a circular beam axis.");
    const auto mid = arc.getPointByProportPara(0.5);
    require(mid.isValidNum() && std::abs(mid.z - start.z) <= model::kGeometryToleranceMm, "Invalid beam arc midpoint.");
    member.arcMidpoint = BR_Point{mid.x, mid.y, mid.z};
}

}  // namespace br::kit
