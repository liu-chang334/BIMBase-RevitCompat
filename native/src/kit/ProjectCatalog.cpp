/**
 * @file ProjectCatalog.cpp
 * @brief 读取工程快照并在写入前复查楼层和截面。
 */
#include "kit/ProjectCatalog.h"
#include "core/SessionId.h"

namespace br::kit {

using namespace PBBim::PBBimStruct;

BPProjectR requireEditableProject() {
    auto *manager = BPApplication::getInstance().getProjectManager();
    auto *project = manager ? manager->getActiveProject() : nullptr;
    require(project && !project->isReadOnly(), "Open an editable BIMBase project.");
    return *project;
}

BPProjectR requireActiveProject(const BPProjectHandle &handle) {
    auto *manager = BPApplication::getInstance().getProjectManager();
    auto *project = manager && handle.isValidHandle() ? manager->getProjectByHandle(handle) : nullptr;
    require(project && project == manager->getActiveProject(), "The original BIMBase project is closed or inactive.");
    return *project;
}

namespace {
/**
 * @brief 读取当前结构楼层表，排除非模型层和夹层，按层底高程升序排列。
 * @return 可用于建模的楼层列表，顺序与会话中的楼层下标对应。
 * @param[in] allowMissingList 允许无活动结构楼层表时返回空目录，写结构构件前仍需严格复查。
 * @throws std::runtime_error 要求的楼层表缺失、楼层高程无效或层高不满足要求。
 */
std::vector<PBStoreyPtr> readModelStoreys(bool allowMissingList = false) {
    auto *manager = PBStoreyManager::GetStoreyManagerByDomain(PBBimDomain::Struct);
    auto list = manager ? manager->GetCurrentStoreyList() : PBStoreyListPtr();
    if (list.get() && list->GetName() == STRUCT_UM_BUILD3D)
        list = manager->GetStoreyListByName(STRUCT_UM_FLOOR_STOREY_LISTNAME);
    if (!list.get() && allowMissingList)
        return {};
    require(list.get(), "Open a structural storey list in BIMBase.");

    std::vector<PBStoreyPtr> result;
    for (const auto &storey : list->GetStoreys()) {
        if (!storey.get() || storey->GetStoreyType() != PBStoreyType::Model || storey->IsMidStorey())
            continue;
        require(std::isfinite(storey->GetElevation()) && std::isfinite(storey->GetHeight()) &&
                    storey->GetHeight() > model::kGeometryToleranceMm,
                "Invalid structural storey elevation or height.");
        result.push_back(storey);
    }
    std::sort(result.begin(), result.end(),
              [](const PBStoreyPtr &a, const PBStoreyPtr &b) { return a->GetElevation() < b->GetElevation(); });
    return result;
}
}  // namespace

std::vector<model::LevelRecord> readLevels(bool allowMissingList) {
    std::vector<model::LevelRecord> levels;
    const auto storeys = readModelStoreys(allowMissingList);
    for (size_t i = 0; i < storeys.size(); ++i) {
        const auto &storey = storeys[i];
        const double base = storey->GetElevation(), height = storey->GetHeight();
        const double top = base + height;
        require(std::isfinite(top) && top > base, "Invalid storey height.");
        levels.push_back({allocateSessionId(), base, storey->getGuid().c_str(), storey->GetPhysicalStoreyNum(), height, i});
        // A gap needs its own roof, not a fictitious storey up to the next base.
        if (i + 1 < storeys.size()) {
            const double gap = storeys[i + 1]->GetElevation() - top;
            require(gap >= -model::kGeometryToleranceMm, "Overlapping structural storeys.");
            if (gap <= model::kGeometryToleranceMm)
                continue;
        }
        levels.push_back({allocateSessionId(), top, {}, 0, 0, SIZE_MAX});
    }
    return levels;
}

std::vector<PBStoreyPtr> verifiedStoreys(const std::vector<model::LevelRecord> &levels) {
    const auto storeys = readModelStoreys();
    size_t checked = 0;
    for (const auto &level : levels) {
        if (!level.heightMm)
            continue;
        require(checked < storeys.size(), "Structural storey list changed.");
        const auto &storey = storeys[checked++];
        require(level.storeyGuid == storey->getGuid().c_str() && level.storeyNumber == storey->GetPhysicalStoreyNum() &&
                    std::abs(level.elevationMm - storey->GetElevation()) <= model::kGeometryToleranceMm &&
                    std::abs(level.heightMm - storey->GetHeight()) <= model::kGeometryToleranceMm,
                "A structural storey changed. Reopen the command.");
    }
    require(checked == storeys.size(), "Structural storey list changed.");
    return storeys;
}

std::deque<FamilySymbolRecord> readFamilySymbols(BPProjectR project) {
    BPDataList rows;
    const auto status =
        BPDataUtil::getDataFromSchemaName(rows, Utf8String(PBM_SCHEMA_COMMONDATA), Utf8String(PBM_CLASS_SECTIONPROFILESTD), project);
    // Some empty projects have no registered section class yet.
    if (status != P3DStatus::SUCCESS) {
        rows.clear();
        require(BPDataUtil::getAllDataFromProject(rows, project) == P3DStatus::SUCCESS,
                "Cannot query standard sections in the active project.");
    }

    std::deque<FamilySymbolRecord> result;
    std::map<std::pair<int, std::wstring>, BR_Id> families;
    std::set<BPDataKey> seen;
    for (const auto &row : rows) {
        if (!row.get() || std::string_view(row->getClassName().c_str()) != PBM_CLASS_SECTIONPROFILESTD)
            continue;
        const auto key = row->getDataKey();
        if (!key.isValid() || !seen.insert(key).second)
            continue;
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto *profile = dynamic_cast<SectionProfile *>(object.get());
        double width = 0, height = 0;
        if (!profile || profile->GetBoundingSize(width, height) != P3DStatus::SUCCESS || !std::isfinite(width) ||
            !std::isfinite(height) || width <= 0 || height <= 0)
            continue;

        std::wstring familyName = profile->GetProfileTypeName().c_str();
        if (familyName.empty())
            familyName = L"BIMBase";
        std::wstring label = profile->GetDescription().c_str();
        if (label.empty())
            label = familyName;
        label += L" #" + std::to_wstring(key.getDataId().getValue());
        for (int category : {BR_COLUMNS, BR_FRAMING}) {
            auto &familyId = families[{category, familyName}];
            if (!familyId)
                familyId = allocateSessionId();
            result.push_back(
                {allocateSessionId(), familyId, category, key, profile->getGuid().c_str(), familyName, label, width, height});
        }
    }
    return result;
}

SectionProfilePtr resolveSectionProfile(BPProjectR project, const FamilySymbolRecord &familySymbol) {
    auto object = BPObjectExtensionManager::Get().getBPObject(project, familySymbol.sectionKey);
    auto *profile = dynamic_cast<SectionProfile *>(object.get());
    double width = 0, height = 0;
    require(profile && familySymbol.sectionGuid == profile->getGuid().c_str() &&
                profile->GetBoundingSize(width, height) == P3DStatus::SUCCESS &&
                std::abs(width - familySymbol.widthMm) <= model::kGeometryToleranceMm &&
                std::abs(height - familySymbol.heightMm) <= model::kGeometryToleranceMm,
            "The selected section was changed or deleted. Reopen the command.");
    return SectionProfilePtr(profile);
}

SectionProfilePtr getOrCreateRectangularProfile(int widthMm, int heightMm) {
    SectionProfilePtr profile;
    require(widthMm > 0 && heightMm > 0 && PBStructBeam::GetOrCreateBeamSect(profile, widthMm, heightMm) == P3DStatus::SUCCESS &&
                profile.get() && profile->getDataKey().isValid(),
            "Cannot get or create the rectangular section.");
    return profile;
}

}  // namespace br::kit
