/**
 * @file MemberDraft.cpp
 * @brief 长度转换、构件楼层定位与提交前的约束校验。
 */
#include "model/MemberDraft.h"
#include "core/Validation.h"
#include <algorithm>
#include <cmath>

namespace br::model {

double toMillimetres(double feet) {
    const double mm = feet * kMillimetresPerFoot;
    require(std::isfinite(mm), "Non-finite coordinate or offset.");
    return mm;
}

BR_Point toMillimetres(BR_Point p) { return {toMillimetres(p.x), toMillimetres(p.y), toMillimetres(p.z)}; }

void MemberDraft::assignFramingLevels(const std::vector<LevelRecord> &levels, size_t index, FramingLevelMode mode) {
    // A standalone roof before a gap cannot be the base of the next storey.
    const bool hasBelow = index > 0 && levels[index - 1].heightMm > 0;
    const bool hasAbove = levels[index].heightMm > 0;
    if (mode == FramingLevelMode::ExplicitConstraints) {
        require(kind != BR_BEAM || hasBelow, "No structural storey below the beam level.");
        baseLevelIndex = kind == BR_BEAM ? index - 1 : index;
        topLevelIndex = index;  // br_new_framing callers set the brace reference level separately.
    } else {
        // Both SDK brace conventions are valid. At a shared level, an axis below it
        // uses that level as the top, otherwise use it as the base.
        const double z = levels[index].elevationMm;
        const bool below = std::max(start.z, end.z) <= z + kGeometryToleranceMm && std::min(start.z, end.z) < z - kGeometryToleranceMm;
        const bool useBelow = hasBelow && (kind == BR_BEAM || below || !hasAbove);
        require(useBelow || hasAbove, "No structural storey adjacent to the reference level.");
        baseLevelIndex = useBelow ? index - 1 : index;
        topLevelIndex = baseLevelIndex + 1;
    }
}

void MemberDraft::prepareForCommit(const std::vector<LevelRecord> &levels) {
    require(levels.at(baseLevelIndex).heightMm > 0 && topLevelIndex == baseLevelIndex + 1,
            "Expected adjacent base and top levels. Check column constraints or brace reference level.");
    if (kind == BR_COLUMN) {
        // A column is staged at zero Z before its level constraints are applied.
        start.z = levels[baseLevelIndex].elevationMm + baseOffsetMm;
        end.z = levels[topLevelIndex].elevationMm + topOffsetMm;
        require(std::isfinite(end.z - start.z) && end.z - start.z > kGeometryToleranceMm, "Column top must be above its base.");
    }
    // Framing endpoints are absolute coordinates, even after changing the brace reference level.
}

}  // namespace br::model
