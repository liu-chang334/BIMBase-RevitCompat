#include "Model.h"

namespace br {
namespace {
using namespace PBBim::PBBimStruct;
constexpr size_t unmatched = SIZE_MAX;

size_t floorOf(PBStructMbrRS &member, const std::vector<Level> &levels) {
    const auto floor = member.GetMbrStorey();
    size_t match = unmatched;
    int matches = 0;
    for (const auto &level : levels) {
        if (!level.height)
            continue;
        if (floor.get() && level.storeyGuid == floor->getGuid().c_str())
            return level.floorIndex;
        if (level.floorNumber == member.GetMbrFloorNo()) {
            match = level.floorIndex;
            ++matches;
        }
    }
    return matches == 1 ? match : unmatched;
}

BR_Point coordinates(GePoint3dCR point) {
    require(std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z),
            "Invalid structural member coordinates.");
    return {point.x, point.y, point.z};
}
}  // namespace

Inventory readInventory(BPProjectR project, const std::vector<Level> &levels) {
    using namespace PBBim::PBBimStruct;
    BPDataList rows;
    require(BPDataUtil::getAllDataFromProject(rows, project) == P3DStatus::SUCCESS,
            "Cannot enumerate structural members.");
    Inventory result;
    for (const auto &row : rows) {
        if (!row.get() || std::string_view(row->getSchemaName().c_str()) != PBM_SCHEMA_STRUCTMODEL)
            continue;
        const auto className = row->getClassName();
        const std::string_view type(className.c_str());
        const int kind = type == PBM_CLASS_STRUCTCOLUMN ? BR_COLUMN : type == PBM_CLASS_STRUCTBEAM ? BR_BEAM :
                         type == PBM_CLASS_STRUCTBRACE ? BR_BRACE : 0;
        if (!kind)
            continue;
        const auto key = row->getDataKey();
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto *member = dynamic_cast<PBStructMbrRS *>(object.get());
        auto *bar = dynamic_cast<PBBimCoreModel::PBBarElement *>(object.get());
        require(key.isValid() && member && bar, "Cannot inspect structural member.");
        auto *brace = dynamic_cast<PBStructBrace *>(object.get());
        require(kind != BR_BRACE || brace, "Invalid brace record.");
        const bool independent = brace && independentBrace(*brace);
        Axis axis{kind, floorOf(*member, levels), coordinates(bar->GetStartPoint()), coordinates(bar->GetEndPoint())};
        const bool marked = (kind != BR_BRACE || independent) && isFrameMember(*bar);
        result.emplace(key, ExistingMember{bar->getGuid().c_str(), axis, bar->IsArc() != 0, independent, marked});
    }
    return result;
}

FrameState &Transaction::snapshot() {
    require(state == State::Started && !failure[0], "A live transaction is required.");
    auto &project = activeProject();
    if (!frame) {
        auto pending = std::make_unique<FrameState>();
        pending->original = readInventory(project, levels);
        require(pending->original.size() <= INT32_MAX, "Too many structural members.");
        frame = std::move(pending);
    }
    return *frame;
}

int Transaction::frameCount() {
    const auto &items = snapshot().original;
    return static_cast<int>(std::count_if(items.begin(), items.end(), [](const auto &item) { return item.second.marked; }));
}

void Transaction::prepareFrame(int expected) {
    require(frame && !frame->staged && !frame->prepared && members.empty() && expected == frameCount(),
            "Inspect the previous frame and confirm its member count before rebuilding.");
    frame->prepared = true;
}

void removeMembers(BPProjectR project, const Inventory &all, const std::vector<BPDataKey> &keys, bool rebuild) {
    const std::set<BPDataKey> removing(keys.begin(), keys.end());
    for (const auto &key : keys) {
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto *member = dynamic_cast<PBObject *>(object.get());
        const auto &before = all.at(key);
        require(member && before.guid == member->getGuid().c_str(), "Member identity changed before deletion.");
        if (rebuild)
            require(before.marked && isFrameMember(*member), "Frame marker changed before rebuilding.");
        if (!rebuild || before.axis.kind == BR_BRACE) {
            auto *brace = dynamic_cast<PBBim::PBBimStruct::PBStructBrace *>(object.get());
            require(brace && independentBrace(*brace), "Cannot remove a truss brace.");
        }
        require(object->deleteFromProject(project) == P3DStatus::SUCCESS &&
                    !BPDataUtil::getDataByKey(key, project).get(), "Cannot remove selected structural member.");
    }
    for (const auto &[key, before] : all) {
        if (!removing.count(key))
            require(BPDataUtil::getDataByKey(key, project).get(), "Removal affected another structural member.");
    }
}

void removePrevious(BPProjectR project, const Inventory &inventory) {
    std::vector<BPDataKey> keys;
    for (int kind : {BR_BRACE, BR_BEAM, BR_COLUMN})
        for (const auto &[key, member] : inventory)
            if (member.marked && member.axis.kind == kind)
                keys.push_back(key);
    if (!keys.empty())
        removeMembers(project, inventory, keys, true);
}
}  // namespace br
