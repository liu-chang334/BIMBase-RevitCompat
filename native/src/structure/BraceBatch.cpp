#include "Model.h"

namespace br {
namespace {
void prepareInventory(FrameState &state) {
    // Keep all straight axes for occupancy. Only independent braces can be modified.
    state.axes.clear();
    state.independent.clear();
    state.interior.clear();
    std::vector<BPDataKey> axisKeys;
    for (const auto &[key, member] : state.original) {
        if (member.independent)
            state.independent.push_back(key);
        if (member.arc || member.axis.floor == SIZE_MAX)
            continue;
        state.axes.push_back(member.axis);
        axisKeys.push_back(key);
    }
    for (auto index : interiorBraceIndices(state.axes)) {
        const auto &key = axisKeys.at(index);
        if (state.original.at(key).independent)
            state.interior.push_back(key);
    }
}
}  // namespace

BR_BracePreview Transaction::previewBraces(const BR_BraceOptions &options) {
    auto &batch = snapshot();
    require(!batch.staged && !batch.prepared && members.empty(), "Use a separate transaction for brace management.");
    batch.preview = {};
    require(options.action >= BR_ADD_BRACES && options.action <= BR_KEEP_PERIMETER, "Invalid brace operation.");
    const bool add = options.action == BR_ADD_BRACES;
    const bool edit = options.action == BR_EDIT_BRACES;
    require(options.material >= (edit ? -1 : 0) && options.material <= BR_Q355, "Invalid material.");
    if (add || (edit && options.change_section))
        require(options.width_mm > 0 && options.height_mm > 0, "Expected positive section dimensions.");
    if (!batch.indexed) {
        prepareInventory(batch);
        batch.indexed = true;
    }
    const int total = static_cast<int>(batch.independent.size());
    int count = total, remaining = total;
    if (add) {
        const double start = options.start_offset * mmPerFoot;
        const double end = options.end_offset * mmPerFoot;
        require(std::isfinite(start) && std::isfinite(end), "Invalid brace offsets.");
        batch.additions = planBraces(batch.axes, options.cross != 0, start, end);
        count = static_cast<int>(batch.additions.size());
        require(count <= INT32_MAX - total, "Too many braces.");
        remaining += count;
    } else if (!edit) {
        if (options.action == BR_KEEP_PERIMETER)
            count = static_cast<int>(batch.interior.size());
        remaining -= count;
    }
    batch.options = options;
    batch.preview = {nextId(), count, remaining};
    return batch.preview;
}

void Transaction::stageBraces(BR_Id id) {
    require(frame && !frame->staged && !frame->prepared && members.empty() &&
                frame->preview.id == id && frame->preview.count > 0, "Empty or expired brace preview.");
    const auto &options = frame->options;
    require(options.action != BR_EDIT_BRACES || options.change_section || options.material >= 0,
            "Select a new section or material.");
    frame->staged = true;
}

void applyBraces(BPProjectR project, const FrameState &batch, const std::vector<PBStoreyPtr> &floors) {
    const auto &options = batch.options;
    if (options.action == BR_ADD_BRACES) {
        const auto profile = rectangularProfile(options.width_mm, options.height_mm);
        for (const auto &axis : batch.additions) {
            Member member{};
            member.kind = BR_BRACE;
            member.start = axis.start;
            member.end = axis.end;
            member.material = options.material;
            insertMember(project, *floors.at(axis.floor), profile, member, false);
        }
    } else if (options.action == BR_EDIT_BRACES) {
        ProfilePtr profile;
        if (options.change_section)
            profile = rectangularProfile(options.width_mm, options.height_mm);
        for (const auto &key : batch.independent)
            editBrace(project, key, profile, options.material);
    } else {
        const auto &keys = options.action == BR_KEEP_PERIMETER ? batch.interior : batch.independent;
        removeMembers(project, batch.original, keys, false);
    }
}
}  // namespace br
