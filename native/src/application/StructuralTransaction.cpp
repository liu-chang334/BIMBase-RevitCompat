/**
 * @file StructuralTransaction.cpp
 * @brief 管理会话状态，复核草稿并在一个 KIT 撤销组内提交。
 */
#include "application/StructuralTransaction.h"
#include "application/FrameEditPlan.h"
#include "application/GridPlan.h"
#include "core/SessionId.h"
#include "kit/UndoGroup.h"

namespace br::application {

StructuralTransaction::StructuralTransaction(BPProjectR project, const char *description, int32_t abiVersion)
    : token_(allocateSessionId()), projectHandle_(project.getProjectHandle()), name_(description), abiVersion_(abiVersion) {
    require(projectHandle_.isValidHandle(), "Invalid BIMBase project handle.");
    levels_ = kit::readLevels(abiVersion_ >= 4);
    if (abiVersion_ >= 4) {
        originalDatums_ = kit::readDatumSnapshot(project);
        datums_.reserve(originalDatums_.size());
        for (const auto &[key, datum] : originalDatums_)
            datums_.push_back({allocateSessionId(), datum.elevationMm, datum.name});
    }
    familySymbols_ = kit::readFamilySymbols(project);
}

StructuralTransaction::~StructuralTransaction() = default;

BPProjectR StructuralTransaction::requireActiveProject() const { return kit::requireActiveProject(projectHandle_); }

void StructuralTransaction::requireWritable() const {
    if (state_ == TransactionState::RecoveryRequired)
        throw RollbackUnconfirmed{};
    require(state_ == TransactionState::Started, "Transaction has ended.");
    require(!failure_[0], failure_);
    requireActiveProject();
}

void StructuralTransaction::recordWriteFailure(const char *message) noexcept {
    if (state_ == TransactionState::Started && !failure_[0])
        strcpy_s(failure_, message[0] ? message : "Structural write failed.");
}

void StructuralTransaction::rollBack() {
    if (state_ == TransactionState::RecoveryRequired)
        throw RollbackUnconfirmed{};
    require(state_ == TransactionState::Started, "Transaction has ended.");
    members_.clear();
    grids_.reset();
    datums_.resize(originalDatums_.size());
    state_ = TransactionState::RolledBack;
}

const model::DatumLevel &StructuralTransaction::createLevel(double elevation) {
    require(abiVersion_ >= 4, "Level creation requires ABI v4.");
    require(!requireActiveProject().isReadOnly(), "The BIMBase project is read-only.");
    require(!frame_ || frame_->action != FrameEditPlan::Action::ApplyBraceBatch, "Use a separate transaction for brace management.");
    datums_.push_back(model::planDatumLevel(datums_, allocateSessionId(), elevation));
    return datums_.back();
}

void StructuralTransaction::commit() {
    auto &project = requireActiveProject();
    const bool rebuild = frame_ && frame_->action == FrameEditPlan::Action::ReplaceFrame;
    const bool batch = frame_ && frame_->action == FrameEditPlan::Action::ApplyBraceBatch;
    const bool addLevels = hasPendingLevels();
    require(!rebuild || !members_.empty(), "Cannot replace a frame with an empty plan.");
    if (!addLevels && !grids_ && !batch && members_.empty()) {
        state_ = TransactionState::Committed;
        return;
    }
    require(!project.isReadOnly(), "The BIMBase project is read-only.");
    // 统一标高和轴线独立于物理楼层，只有构件写入才需要结构楼层表。
    std::vector<PBStoreyPtr> storeys;
    if (batch || !members_.empty())
        storeys = kit::verifiedStoreys(levels_);

    // 在预检与写入两个阶段都保留出错构件的上下文。
    auto forEachMember = [&](auto operation) {
        for (auto &[id, member] : members_) {
            const auto &draft = member.draft;
            try {
                operation(member);
            } catch (const std::exception &error) {
                const char *kind = draft.kind == BR_COLUMN ? "Column" : draft.kind == BR_BEAM ? "Beam" : "Brace";
                const auto sectionId = familySymbols_[draft.familySymbolIndex].sectionKey.getDataId().getValue();
                throw std::runtime_error(std::string(kind) + " #" + std::to_string(id) + ", floor " +
                                         std::to_string(levels_[draft.baseLevelIndex].storeyNumber) + ", section #" +
                                         std::to_string(sectionId) + ": " + error.what());
            }
        }
    };

    std::vector<kit::SectionProfilePtr> profiles(familySymbols_.size());
    forEachMember([&](StagedMember &member) {
        auto &draft = member.draft;
        draft.prepareForCommit(levels_);
        const auto &symbol = familySymbols_[draft.familySymbolIndex];
        if (draft.kind == BR_BEAM)
            require(symbol.heightMm < levels_[draft.baseLevelIndex].heightMm, "Beam section must be lower than the storey height.");
        auto &profile = profiles[draft.familySymbolIndex];
        if (symbol.sectionKey.isValid() && !profile.get())
            profile = kit::resolveSectionProfile(project, symbol);
    });

    bool writingDatums = false;
    bool writingGrids = false;
    auto write = [&] {
        if (addLevels || usesDatum_)
            kit::verifyDatumSnapshot(requireActiveProject(), originalDatums_);
        if (addLevels) {
            kit::insertDatums(project, originalDatums_, datums_, writingDatums);
            // 标高事件可能影响活动工程或楼层。在写构件之前再次确认。
            requireActiveProject();
            if (!members_.empty())
                storeys = kit::verifiedStoreys(levels_);
        }
        if (batch || rebuild) {
            require(kit::readMemberInventory(project, levels_) == frame_->original,
                    "Structural members changed after preview. Reopen the command.");
            if (batch)
                return frame_->applyBraceBatch(project, storeys);
            kit::removeGeneratedFrame(project, frame_->original);
        }
        forEachMember([&](StagedMember &member) {
            const auto &draft = member.draft;
            auto &profile = profiles[draft.familySymbolIndex];
            if (!profile.get()) {
                const auto &symbol = familySymbols_[draft.familySymbolIndex];
                profile = kit::getOrCreateRectangularProfile(static_cast<int>(symbol.widthMm), static_cast<int>(symbol.heightMm));
            }
            auto &storey = *storeys.at(levels_[draft.baseLevelIndex].storeyIndex);
            member.identity = kit::insertMember(project, storey, profile, draft, rebuild);
        });
        if (grids_)
            grids_->identities = kit::insertGrids(requireActiveProject(), grids_->original, grids_->drafts, writingGrids);
    };
    auto verifyWrite = [&] {
        // finishTransaction 可能触发监听器，须在仍能恢复原撤销位置时验证最终数据。
        if (grids_)
            kit::verifyInsertedGrids(requireActiveProject(), grids_->original, grids_->drafts, grids_->identities);
    };
    kit::runInUndoGroup(project, name_, write, verifyWrite, [&] {
        // 撤销位置恢复不代表统一标高管理器的内存缓存已恢复。
        if (writingDatums)
            kit::verifyDatumRollback(requireActiveProject(), originalDatums_, datums_);
        if (writingGrids)
            kit::verifyGridSnapshot(requireActiveProject(), grids_->original);
    });
    state_ = TransactionState::Committed;
}

BR_Key StructuralTransaction::instanceKey(BR_Id id) const {
    require(state_ == TransactionState::Committed, "Instance keys are available only after commit.");
    const auto found = members_.find(id);
    require(found != members_.end(), "Unknown instance ID.");
    return kit::verifiedInstanceKey(requireActiveProject(), found->second.identity);
}

}  // namespace br::application
