/**
 * @file DatumLevel.cpp
 * @brief 统一标高业务规则，不改变结构楼层的底顶邻接关系。
 */
#include "model/DatumLevel.h"
#include "core/Validation.h"
#include <cmath>
#include <set>
#include <utility>

namespace br::model {

DatumLevel planDatumLevel(const std::vector<DatumLevel> &datums, BR_Id id, double elevationFeet) {
    // KIT 2027 按高程查统一标高的判等范围大于构件几何容差，避免出现歧义。
    constexpr double kDatumToleranceMm = 0.03;
    const double elevation = toMillimetres(elevationFeet);
    std::set<std::wstring> names;
    for (const auto &datum : datums) {
        require(std::abs(datum.elevationMm - elevation) > kDatumToleranceMm, "已有相同或过近的统一标高。");
        names.insert(datum.name);
    }

    size_t number = 1;
    std::wstring name;
    do {
        name = L"标高 " + std::to_wstring(number++);
    } while (names.count(name));
    return {id, elevation, std::move(name)};
}

size_t structuralBoundaryIndex(const std::vector<LevelRecord> &levels, double elevationMm) {
    size_t match = SIZE_MAX;
    for (size_t i = 0; i < levels.size(); ++i) {
        if (std::abs(levels[i].elevationMm - elevationMm) > kGeometryToleranceMm)
            continue;
        require(match == SIZE_MAX, "统一标高匹配多个结构楼层边界，无法确定构件归属。");
        match = i;
    }
    require(match != SIZE_MAX, "该统一标高没有对应的结构楼层边界，无法用于结构构件。");
    return match;
}

}  // namespace br::model
