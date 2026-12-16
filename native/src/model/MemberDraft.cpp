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

void MemberDraft::assignColumnLevels(const std::vector<LevelRecord> &levels, size_t index, MemberLevelMode mode) {
    const auto &level = levels.at(index);
    const bool inferTop = mode == MemberLevelMode::ReferenceLevel;
    // SDK 的平面点用零高程。允许新入口直接使用标高面上的点，不能将其高程再叠加到柱底。
    if (std::abs(start.z) > kGeometryToleranceMm) {
        require(inferTop, "Use column level constraints and offsets with a zero-Z placement point.");
        require(std::abs(start.z - level.elevationMm) <= kGeometryToleranceMm,
                "Use a zero-Z column point or a point on the reference level. Set column offsets separately.");
    }
    baseLevelIndex = topLevelIndex = index;
    // 独立层顶上方没有结构层。允许先传层顶、后设底标高，未补齐时由提交预检拒绝。
    if (inferTop && level.heightMm > 0) {
        require(index + 1 < levels.size(), "Missing structural storey top for column.");
        topLevelIndex = index + 1;
    }
}

void MemberDraft::assignFramingLevels(const std::vector<LevelRecord> &levels, size_t index, MemberLevelMode mode) {
    // A standalone roof before a gap cannot be the base of the next storey.
    const bool hasBelow = index > 0 && levels[index - 1].heightMm > 0;
    const bool hasAbove = levels[index].heightMm > 0;
    if (mode == MemberLevelMode::ExplicitConstraints) {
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
        // 点只确定平面位置，最终高程由提交时的底顶约束和偏移唯一确定。
        start.z = levels[baseLevelIndex].elevationMm + baseOffsetMm;
        end.z = levels[topLevelIndex].elevationMm + topOffsetMm;
        require(std::isfinite(end.z - start.z) && end.z - start.z > kGeometryToleranceMm, "Column top must be above its base.");
    }
    // Framing endpoints are absolute coordinates, even after changing the brace reference level.
}

}  // namespace br::model
