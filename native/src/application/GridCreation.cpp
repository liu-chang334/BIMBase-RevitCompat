/**
 * @file GridCreation.cpp
 * @brief 将轴线暂存、命名和按身份读取接入当前结构事务。
 */
#include "application/StructuralTransaction.h"
#include "application/FrameEditPlan.h"
#include "application/GridPlan.h"
#include "core/SessionId.h"
#include "kit/AxisGeometry.h"

namespace br::application {

BR_Id StructuralTransaction::createGrid(const BR_Curve &curve) {
    require(abiVersion_ >= 5, "Grid creation requires ABI v5.");
    require(!frame_ || frame_->action != FrameEditPlan::Action::ApplyBraceBatch, "Use a separate transaction for brace management.");
    auto &project = requireActiveProject();
    require(!project.isReadOnly(), "The BIMBase project is read-only.");
    auto curveMm = model::gridCurveInMillimetres(curve);
    if (curveMm.kind == BR_ARC)
        curveMm.point_on_arc = kit::horizontalArcMidpoint(curveMm.start, curveMm.end, curveMm.point_on_arc);

    if (!grids_) {
        auto plan = std::make_unique<GridPlan>();
        plan->original = kit::readGridSnapshot(project);
        for (const auto &entry : plan->original.grids) {
            plan->occupied.insert(entry.second.name);
            plan->occupied.insert(entry.second.showName);
        }
        grids_ = std::move(plan);
    }
    auto &plan = *grids_;
    // SDK 示例通常只改第一根的名称，后续编号应从最近一根的当前轴号延续。
    auto name = model::nextGridName(plan.drafts.empty() ? std::wstring{} : plan.drafts.back().name, plan.occupied);
    const auto id = allocateSessionId();
    plan.occupied.insert(name);
    plan.indices.emplace(id, plan.drafts.size());
    plan.drafts.push_back({curveMm, std::move(name)});
    return id;
}

size_t StructuralTransaction::gridIndex(BR_Id id) const {
    require(grids_ != nullptr, "No grids in the current transaction.");
    const auto found = grids_->indices.find(id);
    require(found != grids_->indices.end(), "Unknown or expired grid ID.");
    return found->second;
}

void StructuralTransaction::setGridName(BR_Id id, const std::wstring &name) {
    require(!requireActiveProject().isReadOnly(), "The BIMBase project is read-only.");
    const auto index = gridIndex(id);
    auto &current = grids_->drafts.at(index).name;
    model::validateGridName(name);
    if (name == current)
        return;
    require(grids_->occupied.insert(name).second, "Grid name already in use.");
    grids_->occupied.erase(current);
    current = name;
}

const model::GridDraft &StructuralTransaction::grid(BR_Id id) {
    const auto index = gridIndex(id);
    auto &record = grids_->drafts.at(index);
    if (state_ == TransactionState::Committed) {
        // 不保留 KIT 对象指针。撤销、替换或切换工程后不得返回旧草稿。
        record = kit::readGrid(requireActiveProject(), grids_->identities.at(index));
    } else {
        requireWritable();
    }
    return record;
}

}  // namespace br::application
