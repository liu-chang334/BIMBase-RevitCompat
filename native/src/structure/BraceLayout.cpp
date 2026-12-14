#include "BraceLayout.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>

namespace br {
namespace {
constexpr double planTolerance = 1.0;

bool samePlan(BR_Point a, BR_Point b) {
    return std::hypot(a.x - b.x, a.y - b.y) <= planTolerance;
}

bool finitePlan(BR_Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

BR_Point midpoint(BR_Point a, BR_Point b) {
    return {a.x + (b.x - a.x) / 2, a.y + (b.y - a.y) / 2, a.z + (b.z - a.z) / 2};
}

// A beam is interior only when a complete rectangular bay meets each side.
class PlanBeams {
public:
    void add(BR_Point start, BR_Point end) {
        if (!finitePlan(start) || !finitePlan(end) || samePlan(start, end))
            return;
        const auto first = insertNode(start);
        const auto second = insertNode(end);
        if (first != second) {
            neighbors[first].insert(second);
            neighbors[second].insert(first);
        }
    }

    bool interior(BR_Point start, BR_Point end) const {
        if (start.z > end.z)
            std::swap(start, end);
        const auto first = findNode(start);
        if (!first)
            return false;
        const auto second = findNode(end);
        if (second && neighbors[*first].count(*second))
            return interiorBeam(*first, *second);
        if (start.z >= end.z)
            return false;
        // A half-height brace runs from a column line to the beam midpoint.
        std::optional<std::size_t> across;
        for (const auto node : neighbors[*first]) {
            if (!samePlan(end, midpoint(points[*first], points[node])))
                continue;
            if (across)
                return false;
            across = node;
        }
        return across && interiorBeam(*first, *across);
    }

private:
    bool interiorBeam(std::size_t first, std::size_t second) const {
        const auto a = points[first];
        const auto b = points[second];
        const auto dx = b.x - a.x;
        const auto dy = b.y - a.y;
        const auto length = std::hypot(dx, dy);
        if (!std::isfinite(length) || length <= planTolerance)
            return false;

        bool left = false;
        bool right = false;
        for (const auto adjacent : neighbors[first]) {
            const auto c = points[adjacent];
            const auto x = c.x - a.x;
            const auto y = c.y - a.y;
            if (std::abs((dx / length) * x + (dy / length) * y) > planTolerance)
                continue;
            const auto opposite = findNode({b.x + x, b.y + y, 0});
            if (!opposite || !neighbors[second].count(*opposite) || !neighbors[adjacent].count(*opposite))
                continue;
            const auto side = (dx / length) * y - (dy / length) * x;
            left = left || side > planTolerance;
            right = right || side < -planTolerance;
            if (left && right)
                return true;
        }
        return false;
    }

    std::optional<std::size_t> findNode(BR_Point p) const {
        if (!finitePlan(p))
            return std::nullopt;
        std::optional<std::size_t> match;
        const auto last = byX.upper_bound(p.x + planTolerance);
        for (auto it = byX.lower_bound(p.x - planTolerance); it != last; ++it) {
            if (!samePlan(points[it->second], p))
                continue;
            if (match)
                return std::nullopt;
            match = it->second;
        }
        return match;
    }

    std::size_t insertNode(BR_Point p) {
        if (const auto found = findNode(p))
            return *found;
        const auto id = points.size();
        points.push_back(p);
        byX.emplace(p.x, id);
        neighbors.emplace_back();
        return id;
    }

    std::vector<BR_Point> points;
    std::multimap<double, std::size_t> byX;
    std::vector<std::set<std::size_t>> neighbors;
};

}  // namespace

std::vector<Axis> planBraces(const std::vector<Axis> &framing, bool cross, double startMm, double endMm) {
    struct Floor {
        std::vector<const Axis *> columns, beams, braces;
    };
    std::map<size_t, Floor> floors;
    for (const auto &member : framing) {
        auto &floor = floors[member.floor];
        if (member.kind == BR_COLUMN)
            floor.columns.push_back(&member);
        else if (member.kind == BR_BEAM)
            floor.beams.push_back(&member);
        else if (member.kind == BR_BRACE)
            floor.braces.push_back(&member);
    }
    auto byPlan = [](BR_Point a, BR_Point b) {
        return std::tie(a.x, a.y) < std::tie(b.x, b.y);
    };

    std::vector<Axis> result;
    for (const auto &entry : floors) {
        const auto floor = entry.first;
        const auto &[columns, beams, braces] = entry.second;
        std::multimap<double, std::pair<BR_Point, BR_Point>> occupied;
        for (const auto* brace : braces) {
            if (brace->start.z < brace->end.z)
                occupied.emplace(brace->start.x, std::pair{brace->start, brace->end});
            else if (brace->end.z < brace->start.z)
                occupied.emplace(brace->end.x, std::pair{brace->end, brace->start});
        }
        auto hasBrace = [&](BR_Point start, BR_Point end) {
            return std::any_of(occupied.lower_bound(start.x - planTolerance), occupied.upper_bound(start.x + planTolerance),
                               [&](const auto& item) {
                return samePlan(start, item.second.first) && samePlan(end, item.second.second);
            });
        };
        std::multimap<double, std::pair<BR_Point, BR_Point>> columnEnds;
        for (const auto* column : columns) {
            const auto [bottom, top] = column->start.z < column->end.z
                ? std::pair{column->start, column->end} : std::pair{column->end, column->start};
            columnEnds.emplace(top.x, std::pair{bottom, top});
        }
        auto columnBase = [&](BR_Point beamEnd) -> const BR_Point* {
            const BR_Point* matched = nullptr;
            const auto last = columnEnds.upper_bound(beamEnd.x + planTolerance);
            for (auto current = columnEnds.lower_bound(beamEnd.x - planTolerance); current != last; ++current) {
                const auto& [bottom, top] = current->second;
                if (!samePlan(beamEnd, top))
                    continue;
                if (matched)
                    return nullptr;
                matched = &bottom;
            }
            return matched;
        };
        auto append = [&](BR_Point start, BR_Point end) {
            if (end.z <= start.z || hasBrace(start, end))
                return;
            Axis brace{BR_BRACE, floor, start, end};
            brace.start.z += startMm;
            brace.end.z += endMm;
            if (!std::isfinite(brace.end.z - brace.start.z) || brace.end.z <= brace.start.z)
                throw std::invalid_argument("Brace end must be above its start. Check the offsets.");
            if (result.size() == 10000)
                throw std::invalid_argument("Cannot add more than 10,000 braces in one batch.");
            result.push_back(brace);
            occupied.emplace(start.x, std::pair{start, end});
        };
        for (const auto* beam : beams) {
            auto first = beam->start;
            auto second = beam->end;
            if (samePlan(first, second))
                continue;
            if (byPlan(second, first))
                std::swap(first, second);
            const auto peak = midpoint(first, second);
            if (hasBrace(first, peak) || hasBrace(second, peak))
                continue;
            const auto* bottomA = columnBase(first);
            const auto* bottomB = columnBase(second);
            if (!bottomA || !bottomB || bottomA == bottomB || (!cross && hasBrace(*bottomB, first)))
                continue;
            append(*bottomA, second);
            if (cross)
                append(*bottomB, first);
        }
    }
    return result;
}

std::vector<std::size_t> interiorBraceIndices(const std::vector<Axis>& framing) {
    std::map<std::size_t, PlanBeams> floors;
    for (const auto& member : framing)
        if (member.kind == BR_BEAM)
            floors[member.floor].add(member.start, member.end);

    std::vector<std::size_t> interior;
    for (std::size_t i = 0; i < framing.size(); ++i) {
        const auto& member = framing[i];
        if (member.kind != BR_BRACE)
            continue;
        const auto floor = floors.find(member.floor);
        if (floor != floors.end() && floor->second.interior(member.start, member.end))
            interior.push_back(i);
    }
    return interior;
}
}  // namespace br
