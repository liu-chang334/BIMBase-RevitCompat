#include "Model.h"

namespace br {
using namespace PBBim::PBBimStruct;

// UI thread only. IDs never alias another command's catalog or draft objects.
BR_Id nextId() {
    static BR_Id id = 0;
    require(id < INT64_MAX, "Session ID space exhausted.");
    return ++id;
}

std::vector<PBStoreyPtr> activeStoreys() {
    auto *manager = PBStoreyManager::GetStoreyManagerByDomain(PBBimDomain::Struct);
    auto list = manager ? manager->GetCurrentStoreyList() : PBStoreyListPtr();
    if (list.get() && list->GetName() == STRUCT_UM_BUILD3D)
        list = manager->GetStoreyListByName(STRUCT_UM_FLOOR_STOREY_LISTNAME);
    require(list.get(), "Open a structural storey list in BIMBase.");

    std::vector<PBStoreyPtr> result;
    for (const auto &floor : list->GetStoreys()) {
        if (!floor.get() || floor->GetStoreyType() != PBStoreyType::Model || floor->IsMidStorey())
            continue;
        require(std::isfinite(floor->GetElevation()) && std::isfinite(floor->GetHeight()) && floor->GetHeight() > tolerance,
                "Invalid structural storey elevation or height.");
        result.push_back(floor);
    }
    std::sort(result.begin(), result.end(),
              [](const PBStoreyPtr &a, const PBStoreyPtr &b) { return a->GetElevation() < b->GetElevation(); });
    return result;
}

std::deque<Symbol> projectSymbols(BPProjectR project) {
    BPDataList rows;
    const auto status =
        BPDataUtil::getDataFromSchemaName(rows, Utf8String(PBM_SCHEMA_COMMONDATA), Utf8String(PBM_CLASS_SECTIONPROFILESTD), project);
    // Some empty projects have no registered section class yet.
    if (status != P3DStatus::SUCCESS) {
        rows.clear();
        require(BPDataUtil::getAllDataFromProject(rows, project) == P3DStatus::SUCCESS,
                "Cannot query standard sections in the active project.");
    }

    std::deque<Symbol> result;
    std::map<std::pair<int, std::wstring>, BR_Id> families;
    std::set<BPDataKey> seen;
    for (const auto &row : rows) {
        if (!row.get() || std::string_view(row->getClassName().c_str()) != PBM_CLASS_SECTIONPROFILESTD)
            continue;
        const auto key = row->getDataKey();
        if (!key.isValid() || !seen.insert(key).second)
            continue;
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto *profile = dynamic_cast<Profile *>(object.get());
        double width = 0, height = 0;
        if (!profile || profile->GetBoundingSize(width, height) != P3DStatus::SUCCESS || !std::isfinite(width) ||
            !std::isfinite(height) || width <= 0 || height <= 0)
            continue;

        std::wstring family = profile->GetProfileTypeName().c_str();
        if (family.empty())
            family = L"BIMBase";
        std::wstring label = profile->GetDescription().c_str();
        if (label.empty())
            label = family;
        label += L" #" + std::to_wstring(key.getDataId().getValue());
        for (int category : {BR_COLUMNS, BR_FRAMING}) {
            auto &familyId = families[{category, family}];
            if (!familyId)
                familyId = nextId();
            result.push_back({nextId(), familyId, category, key, profile->getGuid().c_str(), family, label, width, height});
        }
    }
    return result;
}

ProfilePtr resolveSection(BPProjectR project, const Symbol &symbol) {
    auto object = BPObjectExtensionManager::Get().getBPObject(project, symbol.section);
    auto *profile = dynamic_cast<Profile *>(object.get());
    double width = 0, height = 0;
    require(profile && symbol.guid == profile->getGuid().c_str() && profile->GetBoundingSize(width, height) == P3DStatus::SUCCESS &&
                std::abs(width - symbol.width) <= tolerance && std::abs(height - symbol.height) <= tolerance,
            "The selected section was changed or deleted. Reopen the command.");
    return ProfilePtr(profile);
}

ProfilePtr rectangularProfile(int widthMm, int heightMm) {
    ProfilePtr profile;
    require(widthMm > 0 && heightMm > 0 &&
                PBStructBeam::GetOrCreateBeamSect(profile, widthMm, heightMm) == P3DStatus::SUCCESS &&
                profile.get() && profile->getDataKey().isValid(),
            "Cannot get or create the rectangular section.");
    return profile;
}

const Symbol &Transaction::rectangle(int category, int widthMm, int heightMm) {
    require(category == BR_COLUMNS || category == BR_FRAMING, "Invalid section category.");
    require(widthMm > 0 && heightMm > 0, "Section dimensions must be positive.");
    BR_Id family = 0;
    for (const auto &symbol : symbols) {
        if (symbol.category != category || symbol.section.isValid())
            continue;
        if (symbol.width == widthMm && symbol.height == heightMm)
            return symbol;
        family = symbol.family;
    }
    if (!family)
        family = nextId();
    auto label = std::to_wstring(widthMm) + L" x " + std::to_wstring(heightMm) + L" mm";
    symbols.push_back({nextId(), family, category, {}, {}, L"Rectangle", label,
                       static_cast<double>(widthMm), static_cast<double>(heightMm)});
    return symbols.back();
}
}  // namespace br
