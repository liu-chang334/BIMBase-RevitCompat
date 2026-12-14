#include "Structure.h"

namespace br {
namespace {
using namespace PBBim::PBBimStruct;
using PBBimCoreModel::PBStandardSectionProfile;
using PBBimCoreModel::PBStandardSectionProfilePtr;
constexpr double tolerance = 0.01;  // mm

// UI thread only. IDs never alias another command's catalog or draft objects.
BR_Id nextId() {
    static BR_Id id = 0;
    require(id < INT64_MAX, "Session ID space exhausted.");
    return ++id;
}

double millimetres(double feet) {
    const double mm = feet * Transaction::mmPerFoot;
    require(std::isfinite(mm), "Non-finite coordinate or offset.");
    return mm;
}

BR_Point millimetres(BR_Point p) {
    return {millimetres(p.x), millimetres(p.y), millimetres(p.z)};
}

template <class T> size_t indexOf(const std::vector<T>& catalog, BR_Id id, const char* error) {
    const auto it = std::lower_bound(catalog.begin(), catalog.end(), id, [](const T& item, BR_Id value) { return item.id < value; });
    require(it != catalog.end() && it->id == id, error);
    return static_cast<size_t>(it - catalog.begin());
}

std::vector<PBStoreyPtr> activeStoreys() {
    auto* manager = PBStoreyManager::GetStoreyManagerByDomain(PBBimDomain::Struct);
    auto list = manager ? manager->GetCurrentStoreyList() : PBStoreyListPtr();
    if (list.get() && list->GetName() == STRUCT_UM_BUILD3D)
        list = manager->GetStoreyListByName(STRUCT_UM_FLOOR_STOREY_LISTNAME);
    require(list.get(), "Open a structural storey list in BIMBase.");

    std::vector<PBStoreyPtr> result;
    for (const auto& floor : list->GetStoreys()) {
        if (!floor.get() || floor->GetStoreyType() != PBStoreyType::Model || floor->IsMidStorey())
            continue;
        require(std::isfinite(floor->GetElevation()) && std::isfinite(floor->GetHeight()) && floor->GetHeight() > tolerance,
                "Invalid structural storey elevation or height.");
        result.push_back(floor);
    }
    std::sort(result.begin(), result.end(), [](const PBStoreyPtr& a, const PBStoreyPtr& b) {
        return a->GetElevation() < b->GetElevation();
    });
    for (size_t i = 1; i < result.size(); ++i) {
        const double previousTop = result[i - 1]->GetElevation() + result[i - 1]->GetHeight();
        require(std::abs(result[i]->GetElevation() - previousTop) <= tolerance,
                "The structural storeys must be contiguous and have distinct elevations.");
    }
    return result;
}

std::vector<Symbol> projectSymbols(BPProjectR project) {
    BPDataList rows;
    const auto status = BPDataUtil::getDataFromSchemaName(rows, Utf8String(PBM_SCHEMA_COMMONDATA),
                                                          Utf8String(PBM_CLASS_SECTIONPROFILESTD), project);
    require(status == P3DStatus::SUCCESS, "Cannot query standard sections in the active project.");

    std::vector<Symbol> result;
    std::map<std::pair<int, std::wstring>, BR_Id> families;
    std::set<BPDataKey> seen;
    for (const auto& row : rows) {
        if (!row.get())
            continue;
        const auto key = row->getDataKey();
        if (!key.isValid() || !seen.insert(key).second)
            continue;
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto* profile = dynamic_cast<PBStandardSectionProfile*>(object.get());
        double width = 0, height = 0;
        if (!profile || profile->GetBoundingSize(width, height) != P3DStatus::SUCCESS ||
            !std::isfinite(width) || !std::isfinite(height) || width <= 0 || height <= 0)
            continue;

        std::wstring family = profile->GetProfileTypeName().c_str();
        if (family.empty())
            family = L"BIMBase";
        std::wstring label = profile->GetDescription().c_str();
        if (label.empty())
            label = family;
        label += L" #" + std::to_wstring(key.getDataId().getValue());
        for (int category : {BR_COLUMNS, BR_FRAMING}) {
            auto& familyId = families[{category, family}];
            if (!familyId)
                familyId = nextId();
            result.push_back({nextId(), familyId, category, key, profile->getGuid().c_str(), family, label, width, height});
        }
    }
    return result;
}

PBStandardSectionProfilePtr resolveSection(BPProjectR project, const Symbol& symbol) {
    auto object = BPObjectExtensionManager::Get().getBPObject(project, symbol.section);
    auto* profile = dynamic_cast<PBStandardSectionProfile*>(object.get());
    double width = 0, height = 0;
    require(profile && symbol.guid == profile->getGuid().c_str() &&
                profile->GetBoundingSize(width, height) == P3DStatus::SUCCESS &&
                std::abs(width - symbol.width) <= tolerance && std::abs(height - symbol.height) <= tolerance,
            "The selected section was changed or deleted. Reopen the command.");
    return PBStandardSectionProfilePtr(profile);
}

void prepare(Member& m, const std::vector<Level>& levels) {
    require(m.top == m.base + 1, "Expected adjacent base and top levels. Check column constraints or brace reference level.");
    if (m.kind == BR_COLUMN) {
        // The sample supplies (x,y,0) and a placement level, then sets both constraints.
        m.start.z = levels[m.base].elevation + m.baseOffset;
        m.end.z = levels[m.top].elevation + m.topOffset;
        require(std::isfinite(m.end.z - m.start.z) && m.end.z - m.start.z > tolerance,
                "Column top must be above its base.");
    }
    // Framing endpoints are absolute coordinates, even after changing the brace reference level.
}

GePoint3d position(BR_Point p) {
    return GePoint3d::create(p.x, p.y, p.z);
}

bool samePosition(GePoint3dCR actual, BR_Point expected) {
    return std::hypot(actual.x - expected.x, actual.y - expected.y, actual.z - expected.z) <= tolerance;
}

template <class T> void insertMember(BPProjectR project, PBStorey& floor, PBStandardSectionProfile& section, Member& m) {
    BPRefCountedPtr<T> object = T::Create();
    require(object.get(), "KIT could not create a structural member.");
    if constexpr (std::is_same_v<T, PBStructColumn>)
        object->SetHeight(m.end.z - m.start.z);
    object->SetPosition(position(m.start), position(m.end));
    object->SetMbrFloorNo(floor.GetPhysicalStoreyNum());
    object->SetTmpRelatedSectionProfile(section);
    object->SetProfileKey(section.getDataKey());
    object->SetMaterialSameAsFloor(TRUE);
    require(object->addToPBProject(project, floor) == SUCCESS, "addToPBProject failed for a structural member.");
    m.key = object->getDataKey();
    require(m.key.isValid(), "KIT did not assign a business key.");

    auto persisted = BPObjectExtensionManager::Get().getBPObject(project, m.key);
    auto* saved = dynamic_cast<T*>(persisted.get());
    require(saved && samePosition(saved->GetStartPoint(), m.start) && samePosition(saved->GetEndPoint(), m.end),
            "Saved structural axis does not match the requested endpoints.");
    PBStandardSectionProfile related;
    require(saved->GetRelatedSectionProfile(related, &project) == P3DStatus::SUCCESS && related.getDataKey() == section.getDataKey(),
            "Saved structural member does not reference the chosen section.");
    m.guid = saved->getGuid().c_str();
}

// Preserve the failing draft ID even though a failed group has no persistent keys.
template <class Operation> void forMembers(Transaction& tx, Operation operation) {
    for (auto& [id, m] : tx.members) {
        try {
            operation(m);
        } catch (const std::exception& error) {
            const char* kind = m.kind == BR_COLUMN ? "Column" : m.kind == BR_BEAM ? "Beam" : "Brace";
            throw std::runtime_error(std::string(kind) + " #" + std::to_string(id) + ", floor " +
                                     std::to_string(tx.levels[m.base].floorNumber) + ", section #" +
                                     std::to_string(tx.symbols[m.symbol].section.getDataId().getValue()) + ": " + error.what());
        }
    }
}

template <class Write> void writeGroup(BPProjectR project, const std::string& name, Write write) {
    auto* manager = BPApplication::getInstance().getTransactionManager();
    require(manager && manager->isActive() && manager->isTransactionEnable(project), "Project undo is disabled.");
    require(manager->getTxnGroupCount() == 0, "Cannot start a nested KIT transaction group.");
    manager->finishTransaction();
    const auto saved = manager->getCurrTransactionPos();
    require(saved.m_pos >= 0, "Cannot save the undo position.");

    bool open = false;
    auto finish = [&] {
        if (open) {
            manager->endTransactionGroup();
            open = false;
        }
        manager->finishTransaction();
    };
    try {
        manager->startTransactionGroup(true);
        open = true;
        manager->setTransactionDescription(name.c_str());
        write();
        finish();
    } catch (...) {
        // Even a listener that throws during finalization must not prevent cancellation.
        bool flushed = false;
        try {
            finish();
            flushed = true;
        } catch (...) {
        }
        bool reverted = false;
        try {
            // KIT can report ERROR for an empty group with an unchanged undo position.
            const auto status = manager->cancelToPos(saved, false);
            reverted = (status == P3DStatus::SUCCESS || flushed) && manager->getCurrTransactionPos().m_pos == saved.m_pos &&
                       manager->getTxnGroupCount() == 0;
        } catch (...) {
        }
        if (!reverted)
            throw RollbackUnconfirmed{};
        throw;
    }
}
}  // namespace

Transaction::Transaction(BPProjectR project, const char* description)
    : token(nextId()), projectHandle(project.getProjectHandle()), name(description) {
    require(projectHandle.isValidHandle(), "Invalid BIMBase project handle.");
    const auto floors = activeStoreys();
    for (const auto& floor : floors)
        levels.push_back({nextId(), floor->GetElevation(), floor->getGuid().c_str(), floor->GetPhysicalStoreyNum()});
    if (!floors.empty()) {
        const double top = floors.back()->GetElevation() + floors.back()->GetHeight();
        require(std::isfinite(top), "Invalid roof elevation.");
        levels.push_back({nextId(), top, {}, 0});
    }
    symbols = projectSymbols(project);
}

BPProjectR Transaction::activeProject() const {
    auto* manager = BPApplication::getInstance().getProjectManager();
    auto* project = manager && projectHandle.isValidHandle() ? manager->getProjectByHandle(projectHandle) : nullptr;
    require(project && project == manager->getActiveProject(), "The original BIMBase project is closed or inactive.");
    return *project;
}

BR_Id Transaction::add(int kind, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level) {
    const auto type = indexOf(symbols, symbol, "Unknown family symbol ID.");
    const auto placement = indexOf(levels, level, "Unknown placement level ID.");
    require(symbols[type].category == (kind == BR_COLUMN ? BR_COLUMNS : BR_FRAMING), "Incompatible structural symbol category.");
    start = millimetres(start);
    end = millimetres(end);
    if (kind == BR_COLUMN) {
        require(std::abs(start.z) <= tolerance, "Use column level constraints and offsets with a zero-Z placement point.");
    } else {
        const double length = std::hypot(end.x - start.x, end.y - start.y, end.z - start.z);
        require(std::isfinite(length) && length > tolerance, "Invalid or degenerate structural axis.");
    }
    // Beams are hosted by the storey below their level. Columns and braces receive
    // their final level constraints via subsequent Parameter.Set calls.
    require(kind != BR_BEAM || placement > 0, "No structural storey below the beam level.");
    const auto id = nextId();
    members.emplace(id, Member{kind, type, kind == BR_BEAM ? placement - 1 : placement, placement, start, end});
    return id;
}

Member& Transaction::findMember(BR_Id id) {
    const auto found = members.find(id);
    require(found != members.end(), "Unknown instance ID.");
    return found->second;
}

void Transaction::setLevel(BR_Id instance, int64_t parameter, BR_Id level) {
    auto& m = findMember(instance);
    const auto index = indexOf(levels, level, "Unknown level ID.");
    if (m.kind == BR_COLUMN && parameter == BR_BASE_LEVEL)
        m.base = index;
    else if ((m.kind == BR_COLUMN && parameter == BR_TOP_LEVEL) || (m.kind == BR_BRACE && parameter == BR_REFERENCE_LEVEL))
        m.top = index;
    else
        throw std::invalid_argument("Unsupported level parameter for this instance.");
}

void Transaction::setOffset(BR_Id instance, int64_t parameter, double feet) {
    auto& m = findMember(instance);
    require(m.kind == BR_COLUMN, "Offsets require a structural column.");
    if (parameter == BR_BASE_OFFSET)
        m.baseOffset = millimetres(feet);
    else if (parameter == BR_TOP_OFFSET)
        m.topOffset = millimetres(feet);
    else
        throw std::invalid_argument("Unsupported column offset parameter.");
}

void Transaction::commit(BPProjectR project) {
    if (members.empty()) {
        state = State::Committed;
        return;
    }
    require(!project.isReadOnly(), "The BIMBase project is read-only.");
    const auto floors = activeStoreys();
    require(floors.size() + 1 == levels.size(), "Structural storey list changed.");
    for (size_t i = 0; i < floors.size(); ++i) {
        const auto& floor = floors[i];
        require(levels[i].storeyGuid == floor->getGuid().c_str() && levels[i].floorNumber == floor->GetPhysicalStoreyNum() &&
                    std::abs(levels[i].elevation - floor->GetElevation()) <= tolerance &&
                    std::abs(levels[i + 1].elevation - floor->GetElevation() - floor->GetHeight()) <= tolerance,
                "A structural storey changed. Reopen the command.");
    }

    std::vector<PBStandardSectionProfilePtr> profiles(symbols.size());
    forMembers(*this, [&](Member& m) {
        prepare(m, levels);
        if (!profiles[m.symbol].get())
            profiles[m.symbol] = resolveSection(project, symbols[m.symbol]);
    });
    writeGroup(project, name, [&] {
        forMembers(*this, [&](Member& m) {
            auto& floor = *floors[m.base];
            auto& profile = *profiles[m.symbol];
            switch (m.kind) {
            case BR_COLUMN:
                insertMember<PBStructColumn>(project, floor, profile, m);
                break;
            case BR_BEAM:
                insertMember<PBStructBeam>(project, floor, profile, m);
                break;
            case BR_BRACE:
                insertMember<PBStructBrace>(project, floor, profile, m);
                break;
            default:
                throw std::invalid_argument("Unsupported structural member.");
            }
        });
    });
    state = State::Committed;
}

BR_Key Transaction::instanceKey(BR_Id id) const {
    require(state == State::Committed, "Instance keys are available only after commit.");
    const auto found = members.find(id);
    require(found != members.end(), "Unknown instance ID.");
    const auto& m = found->second;
    auto object = BPObjectExtensionManager::Get().getBPObject(activeProject(), m.key);
    require(object.get() && m.guid == object->getGuid().c_str(), "Instance was deleted, undone or replaced.");
    return businessKey(m.key);
}
}  // namespace br
