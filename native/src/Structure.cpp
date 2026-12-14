#include "structure/Model.h"

namespace br {
namespace {
double millimetres(double feet) {
    const double mm = feet * Transaction::mmPerFoot;
    require(std::isfinite(mm), "Non-finite coordinate or offset.");
    return mm;
}

BR_Point millimetres(BR_Point p) { return {millimetres(p.x), millimetres(p.y), millimetres(p.z)}; }

template <class Catalog> size_t indexOf(const Catalog &catalog, BR_Id id, const char *error) {
    const auto it = std::lower_bound(catalog.begin(), catalog.end(), id, [](const auto &item, BR_Id value) { return item.id < value; });
    require(it != catalog.end() && it->id == id, error);
    return static_cast<size_t>(it - catalog.begin());
}

void prepare(Member &m, const std::vector<Level> &levels) {
    require(levels.at(m.base).height > 0 && m.top == m.base + 1, "Expected adjacent base and top levels. Check column constraints or brace reference level.");
    if (m.kind == BR_COLUMN) {
        // The sample supplies (x,y,0) and a placement level, then sets both constraints.
        m.start.z = levels[m.base].elevation + m.baseOffset;
        m.end.z = levels[m.top].elevation + m.topOffset;
        require(std::isfinite(m.end.z - m.start.z) && m.end.z - m.start.z > tolerance, "Column top must be above its base.");
    }
    // Framing endpoints are absolute coordinates, even after changing the brace reference level.
}

// Preserve the failing draft ID even though a failed group has no persistent keys.
template <class Operation> void forMembers(Transaction &tx, Operation operation) {
    for (auto &[id, m] : tx.members) {
        try {
            operation(m);
        } catch (const std::exception &error) {
            const char *kind = m.kind == BR_COLUMN ? "Column" : m.kind == BR_BEAM ? "Beam" : "Brace";
            throw std::runtime_error(std::string(kind) + " #" + std::to_string(id) + ", floor " +
                                     std::to_string(tx.levels[m.base].floorNumber) + ", section #" +
                                     std::to_string(tx.symbols[m.symbol].section.getDataId().getValue()) + ": " + error.what());
        }
    }
}

template <class Write> void writeGroup(BPProjectR project, const std::string &name, Write write) {
    auto *manager = BPApplication::getInstance().getTransactionManager();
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

Transaction::Transaction(BPProjectR project, const char *description)
    : token(nextId()), projectHandle(project.getProjectHandle()), name(description) {
    require(projectHandle.isValidHandle(), "Invalid BIMBase project handle.");
    const auto floors = activeStoreys();
    for (size_t i = 0; i < floors.size(); ++i) {
        const auto &floor = floors[i];
        const double base = floor->GetElevation(), height = floor->GetHeight();
        const double top = base + height;
        require(std::isfinite(top) && top > base, "Invalid storey height.");
        levels.push_back({nextId(), base, floor->getGuid().c_str(), floor->GetPhysicalStoreyNum(), height, i});
        // A gap needs its own roof, not a fictitious storey up to the next base.
        if (i + 1 < floors.size()) {
            const double gap = floors[i + 1]->GetElevation() - top;
            require(gap >= -tolerance, "Overlapping structural storeys.");
            if (gap <= tolerance)
                continue;
        }
        levels.push_back({nextId(), top, {}, 0, 0, SIZE_MAX});
    }
    symbols = projectSymbols(project);
}

Transaction::~Transaction() = default;

BPProjectR Transaction::activeProject() const {
    auto *manager = BPApplication::getInstance().getProjectManager();
    auto *project = manager && projectHandle.isValidHandle() ? manager->getProjectByHandle(projectHandle) : nullptr;
    require(project && project == manager->getActiveProject(), "The original BIMBase project is closed or inactive.");
    return *project;
}

BR_Id Transaction::add(int kind, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level) {
    require(!frame || !frame->staged, "Cannot mix a brace batch with new members.");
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

Member &Transaction::findMember(BR_Id id) {
    const auto found = members.find(id);
    require(found != members.end(), "Unknown instance ID.");
    return found->second;
}

void Transaction::setLevel(BR_Id instance, int64_t parameter, BR_Id level) {
    auto &m = findMember(instance);
    const auto index = indexOf(levels, level, "Unknown level ID.");
    if (m.kind == BR_COLUMN && parameter == BR_BASE_LEVEL)
        m.base = index;
    else if ((m.kind == BR_COLUMN && parameter == BR_TOP_LEVEL) || (m.kind == BR_BRACE && parameter == BR_REFERENCE_LEVEL))
        m.top = index;
    else
        throw std::invalid_argument("Unsupported level parameter for this instance.");
}

void Transaction::setOffset(BR_Id instance, int64_t parameter, double feet) {
    auto &m = findMember(instance);
    require(m.kind == BR_COLUMN, "Offsets require a structural column.");
    if (parameter == BR_BASE_OFFSET)
        m.baseOffset = millimetres(feet);
    else if (parameter == BR_TOP_OFFSET)
        m.topOffset = millimetres(feet);
    else
        throw std::invalid_argument("Unsupported column offset parameter.");
}

void Transaction::setMaterial(BR_Id id, int material) {
    require(material >= BR_FOLLOW_STOREY && material <= BR_Q355, "Invalid structural material.");
    findMember(id).material = material;
}

void Transaction::commit(BPProjectR project) {
    const bool rebuild = frame && frame->prepared;
    const bool batch = frame && frame->staged;
    require(!rebuild || !members.empty(), "Cannot replace a frame with an empty plan.");
    if (!batch && members.empty()) {
        state = State::Committed;
        return;
    }
    require(!project.isReadOnly(), "The BIMBase project is read-only.");
    const auto floors = activeStoreys();
    size_t checked = 0;
    for (const auto &level : levels) {
        if (!level.height)
            continue;
        require(checked < floors.size(), "Structural storey list changed.");
        const auto &floor = floors[checked++];
        require(level.storeyGuid == floor->getGuid().c_str() && level.floorNumber == floor->GetPhysicalStoreyNum() &&
                    std::abs(level.elevation - floor->GetElevation()) <= tolerance &&
                    std::abs(level.height - floor->GetHeight()) <= tolerance,
                "A structural storey changed. Reopen the command.");
    }
    require(checked == floors.size(), "Structural storey list changed.");

    std::vector<ProfilePtr> profiles(symbols.size());
    forMembers(*this, [&](Member &m) {
        prepare(m, levels);
        const auto &symbol = symbols[m.symbol];
        if (m.kind == BR_BEAM)
            require(symbol.height < levels[m.base].height, "Beam section must be lower than the storey height.");
        if (symbol.section.isValid() && !profiles[m.symbol].get())
            profiles[m.symbol] = resolveSection(project, symbol);
    });
    writeGroup(project, name, [&] {
        if (batch || rebuild) {
            require(readInventory(project, levels) == frame->original,
                    "Structural members changed after preview. Reopen the command.");
            if (batch)
                return applyBraces(project, *frame, floors);
            removePrevious(project, frame->original);
        }
        forMembers(*this, [&](Member &m) {
            auto &profile = profiles[m.symbol];
            if (!profile.get()) {
                const auto &symbol = symbols[m.symbol];
                profile = rectangularProfile(static_cast<int>(symbol.width), static_cast<int>(symbol.height));
            }
            insertMember(project, *floors.at(levels[m.base].floorIndex), profile, m, rebuild);
        });
    });
    state = State::Committed;
}

BR_Key Transaction::instanceKey(BR_Id id) const {
    require(state == State::Committed, "Instance keys are available only after commit.");
    const auto found = members.find(id);
    require(found != members.end(), "Unknown instance ID.");
    const auto &m = found->second;
    auto object = BPObjectExtensionManager::Get().getBPObject(activeProject(), m.key);
    require(object.get() && m.guid == object->getGuid().c_str(), "Instance was deleted, undone or replaced.");
    return businessKey(m.key);
}
}  // namespace br
