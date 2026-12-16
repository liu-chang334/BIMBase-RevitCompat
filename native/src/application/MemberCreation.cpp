/**
 * @file MemberCreation.cpp
 * @brief 解析目录 ID，暂存柱、梁、支撑、参数和临时截面。
 */
#include "application/StructuralTransaction.h"
#include "application/FrameEditPlan.h"
#include "core/SessionId.h"
#include "kit/AxisGeometry.h"

namespace br::application {

namespace {
template <class Catalog> size_t catalogIndex(const Catalog &catalog, BR_Id id, const char *error) {
    const auto it =
        std::lower_bound(catalog.begin(), catalog.end(), id, [](const auto &item, BR_Id value) { return item.id < value; });
    require(it != catalog.end() && it->id == id, error);
    return static_cast<size_t>(it - catalog.begin());
}
}  // namespace

size_t StructuralTransaction::placementLevelIndex(BR_Id id) {
    // 开启会话时先分配结构边界 ID，随后才登记统一标高。两个目录各自按 ID 递增。
    if (datums_.empty() || id < datums_.front().id)
        return catalogIndex(levels_, id, "Unknown placement level ID.");
    const auto &datum = datums_[catalogIndex(datums_, id, "Unknown datum level ID.")];
    const auto index = model::structuralBoundaryIndex(levels_, datum.elevationMm);
    usesDatum_ = true;
    return index;
}

BR_Id StructuralTransaction::stageMember(model::MemberDraft member, BR_Id familySymbolId) {
    require(!frame_ || frame_->action != FrameEditPlan::Action::ApplyBraceBatch, "Cannot mix a brace batch with new members.");
    member.familySymbolIndex = catalogIndex(familySymbols_, familySymbolId, "Unknown family symbol ID.");
    require(familySymbols_[member.familySymbolIndex].category == (member.kind == BR_COLUMN ? BR_COLUMNS : BR_FRAMING),
            "Incompatible structural symbol category.");
    const auto id = allocateSessionId();
    members_.emplace(id, StagedMember{std::move(member), {}});
    return id;
}

BR_Id StructuralTransaction::createFamilyInstance(BR_Point location, BR_Id familySymbolId, BR_Id levelId, int structuralType,
                                                  model::MemberLevelMode placement) {
    require(placement == model::MemberLevelMode::ExplicitConstraints || abiVersion_ >= 6, "Point placement requires ABI v6.");
    require(structuralType == BR_COLUMN, "Point placement requires a structural column.");
    model::MemberDraft draft{};
    draft.kind = BR_COLUMN;
    const auto index = placementLevelIndex(levelId);
    draft.start = draft.end = model::toMillimetres(location);
    draft.assignColumnLevels(levels_, index, placement);
    return stageMember(std::move(draft), familySymbolId);
}

BR_Id StructuralTransaction::createFamilyInstance(const BR_Curve &curve, BR_Id familySymbolId, BR_Id levelId, int structuralType,
                                                  model::MemberLevelMode placement) {
    require(structuralType == BR_BEAM || structuralType == BR_BRACE, "Curve placement requires a beam or brace.");
    require(curve.kind == BR_LINE || (curve.kind == BR_ARC && structuralType == BR_BEAM),
            "Expected a bounded line or a circular beam arc.");
    model::MemberDraft draft{};
    draft.kind = structuralType;
    draft.start = model::toMillimetres(curve.start);
    draft.end = model::toMillimetres(curve.end);
    const double length = std::hypot(draft.end.x - draft.start.x, draft.end.y - draft.start.y, draft.end.z - draft.start.z);
    require(std::isfinite(length) && length > model::kGeometryToleranceMm, "Invalid or degenerate structural axis.");
    if (curve.kind == BR_ARC)
        draft.arcMidpoint = kit::horizontalArcMidpoint(draft.start, draft.end, model::toMillimetres(curve.point_on_arc));

    const auto index = placementLevelIndex(levelId);
    draft.assignFramingLevels(levels_, index, placement);
    return stageMember(std::move(draft), familySymbolId);
}

model::MemberDraft &StructuralTransaction::findMember(BR_Id id) {
    const auto found = members_.find(id);
    require(found != members_.end(), "Unknown instance ID.");
    return found->second.draft;
}

void StructuralTransaction::setLevel(BR_Id instance, int64_t parameter, BR_Id levelId) {
    auto &draft = findMember(instance);
    const auto index = placementLevelIndex(levelId);
    if (draft.kind == BR_COLUMN && parameter == BR_BASE_LEVEL)
        draft.baseLevelIndex = index;
    else if ((draft.kind == BR_COLUMN && parameter == BR_TOP_LEVEL) || (draft.kind == BR_BRACE && parameter == BR_REFERENCE_LEVEL))
        draft.topLevelIndex = index;
    else
        throw std::invalid_argument("Unsupported level parameter for this instance.");
}

void StructuralTransaction::setOffset(BR_Id instance, int64_t parameter, double feet) {
    auto &draft = findMember(instance);
    require(draft.kind == BR_COLUMN, "Offsets require a structural column.");
    if (parameter == BR_BASE_OFFSET)
        draft.baseOffsetMm = model::toMillimetres(feet);
    else if (parameter == BR_TOP_OFFSET)
        draft.topOffsetMm = model::toMillimetres(feet);
    else
        throw std::invalid_argument("Unsupported column offset parameter.");
}

void StructuralTransaction::setMaterial(BR_Id instance, int material) {
    require(material >= BR_FOLLOW_STOREY && material <= BR_Q355, "Invalid structural material.");
    findMember(instance).material = material;
}

const kit::FamilySymbolRecord &StructuralTransaction::getOrAddRectangularSymbol(int category, int widthMm, int heightMm) {
    require(category == BR_COLUMNS || category == BR_FRAMING, "Invalid section category.");
    require(widthMm > 0 && heightMm > 0, "Section dimensions must be positive.");
    BR_Id familyId = 0;
    for (const auto &familySymbol : familySymbols_) {
        if (familySymbol.category != category || familySymbol.sectionKey.isValid())
            continue;
        if (familySymbol.widthMm == widthMm && familySymbol.heightMm == heightMm)
            return familySymbol;
        familyId = familySymbol.familyId;
    }
    if (!familyId)
        familyId = allocateSessionId();
    auto label = std::to_wstring(widthMm) + L" x " + std::to_wstring(heightMm) + L" mm";
    familySymbols_.push_back({allocateSessionId(),
                              familyId,
                              category,
                              {},
                              {},
                              L"Rectangle",
                              label,
                              static_cast<double>(widthMm),
                              static_cast<double>(heightMm)});
    return familySymbols_.back();
}

}  // namespace br::application
