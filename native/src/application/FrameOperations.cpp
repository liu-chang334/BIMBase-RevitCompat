/**
 * @file FrameOperations.cpp
 * @brief 管理框架替换与支撑批次的预览、确认及提交。
 */
#include "application/StructuralTransaction.h"
#include "application/FrameEditPlan.h"
#include "core/SessionId.h"

namespace br::application {

FrameEditPlan &StructuralTransaction::framePlan() {
    require(state_ == TransactionState::Started && !failure_[0], "A live transaction is required.");
    auto &project = requireActiveProject();
    if (!frame_) {
        auto pending = std::make_unique<FrameEditPlan>();
        pending->original = kit::readMemberInventory(project, levels_);
        require(pending->original.size() <= INT32_MAX, "Too many structural members.");
        frame_ = std::move(pending);
    }
    return *frame_;
}

int StructuralTransaction::generatedFrameCount() {
    const auto &items = framePlan().original;
    return static_cast<int>(std::count_if(items.begin(), items.end(), [](const auto &item) { return item.second.marked; }));
}

void StructuralTransaction::prepareFrameReplacement(int expected) {
    require(frame_ && frame_->action == FrameEditPlan::Action::None && members_.empty() && expected == generatedFrameCount(),
            "Inspect the previous frame and confirm its member count before rebuilding.");
    frame_->action = FrameEditPlan::Action::ReplaceFrame;
}

void FrameEditPlan::indexBraceCandidates() {
    // Keep all straight axes for occupancy. Only independent braces can be modified.
    axes.clear();
    independentBraceKeys.clear();
    interiorBraceKeys.clear();
    std::vector<BPDataKey> axisKeys;
    for (const auto &[key, member] : original) {
        if (member.independent)
            independentBraceKeys.push_back(key);
        if (member.arc || member.axis.storeyIndex == SIZE_MAX)
            continue;
        axes.push_back(member.axis);
        axisKeys.push_back(key);
    }
    for (auto index : model::findInteriorBraceIndices(axes)) {
        const auto &key = axisKeys.at(index);
        if (original.at(key).independent)
            interiorBraceKeys.push_back(key);
    }
    braceIndexReady = true;
}

BR_BracePreview StructuralTransaction::previewBraces(const BR_BraceOptions &options) {
    auto &batch = framePlan();
    require(batch.action == FrameEditPlan::Action::None && members_.empty() && !hasPendingLevels() && !grids_,
            "Use a separate transaction for brace management.");
    batch.preview = {};
    require(options.action >= BR_ADD_BRACES && options.action <= BR_KEEP_PERIMETER, "Invalid brace operation.");
    const bool add = options.action == BR_ADD_BRACES;
    const bool edit = options.action == BR_EDIT_BRACES;
    require(options.material >= (edit ? -1 : 0) && options.material <= BR_Q355, "Invalid material.");
    if (add || (edit && options.change_section))
        require(options.width_mm > 0 && options.height_mm > 0, "Expected positive section dimensions.");
    if (!batch.braceIndexReady)
        batch.indexBraceCandidates();
    const int total = static_cast<int>(batch.independentBraceKeys.size());
    int count = total, remaining = total;
    if (add) {
        const double start = options.start_offset * model::kMillimetresPerFoot;
        const double end = options.end_offset * model::kMillimetresPerFoot;
        require(std::isfinite(start) && std::isfinite(end), "Invalid brace offsets.");
        batch.braceAdditions = model::planMissingBraces(batch.axes, options.cross != 0, start, end);
        count = static_cast<int>(batch.braceAdditions.size());
        require(count <= INT32_MAX - total, "Too many braces.");
        remaining += count;
    } else if (!edit) {
        if (options.action == BR_KEEP_PERIMETER)
            count = static_cast<int>(batch.interiorBraceKeys.size());
        remaining -= count;
    }
    batch.options = options;
    batch.preview = {allocateSessionId(), count, remaining};
    return batch.preview;
}

void StructuralTransaction::stageBraces(BR_Id previewId) {
    require(frame_ && frame_->action == FrameEditPlan::Action::None && members_.empty() && !hasPendingLevels() && !grids_ &&
                frame_->preview.id == previewId && frame_->preview.count > 0,
            "Empty or expired brace preview.");
    const auto &options = frame_->options;
    require(options.action != BR_EDIT_BRACES || options.change_section || options.material >= 0, "Select a new section or material.");
    frame_->action = FrameEditPlan::Action::ApplyBraceBatch;
}

void FrameEditPlan::applyBraceBatch(BPProjectR project, const std::vector<PBStoreyPtr> &storeys) const {
    if (options.action == BR_ADD_BRACES) {
        const auto profile = kit::getOrCreateRectangularProfile(options.width_mm, options.height_mm);
        for (const auto &axis : braceAdditions) {
            model::MemberDraft member{};
            member.kind = BR_BRACE;
            member.start = axis.start;
            member.end = axis.end;
            member.material = options.material;
            kit::insertMember(project, *storeys.at(axis.storeyIndex), profile, member, false);
        }
    } else if (options.action == BR_EDIT_BRACES) {
        kit::SectionProfilePtr profile;
        if (options.change_section)
            profile = kit::getOrCreateRectangularProfile(options.width_mm, options.height_mm);
        for (const auto &key : independentBraceKeys)
            kit::updateBrace(project, key, profile, options.material);
    } else {
        const auto &keys = options.action == BR_KEEP_PERIMETER ? interiorBraceKeys : independentBraceKeys;
        kit::removeMembers(project, original, keys, false);
    }
}

}  // namespace br::application
