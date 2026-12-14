#pragma once
#include "bimbase_revit.h"
#include <vector>

namespace br {
// Pure geometry. Coordinates here are in KIT millimetres.
struct Axis {
    int kind;
    size_t floor;
    BR_Point start, end;

    bool operator==(const Axis &other) const {
        return kind == other.kind && floor == other.floor &&
               start.x == other.start.x && start.y == other.start.y && start.z == other.start.z &&
               end.x == other.end.x && end.y == other.end.y && end.z == other.end.z;
    }
};

std::vector<Axis> planBraces(const std::vector<Axis> &framing, bool cross, double startMm, double endMm);
std::vector<size_t> interiorBraceIndices(const std::vector<Axis> &framing);
}  // namespace br
