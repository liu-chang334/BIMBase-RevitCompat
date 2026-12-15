/**
 * @file MemberInventory.cpp
 * @brief 读取工程构件清单，按 GUID 和管理范围校验删除目标。
 */
#include "kit/MemberStore.h"
#include "core/Validation.h"

namespace br::kit {

namespace {
using namespace PBBim::PBBimStruct;
constexpr size_t kUnmatchedStorey = SIZE_MAX;

size_t findStoreyIndex(PBStructMbrRS &member, const std::vector<model::LevelRecord> &levels) {
    const auto storey = member.GetMbrStorey();
    size_t match = kUnmatchedStorey;
    int matches = 0;
    for (const auto &level : levels) {
        if (!level.heightMm)
            continue;
        if (storey.get() && level.storeyGuid == storey->getGuid().c_str())
            return level.storeyIndex;
        if (level.storeyNumber == member.GetMbrFloorNo()) {
            match = level.storeyIndex;
            ++matches;
        }
    }
    return matches == 1 ? match : kUnmatchedStorey;
}

BR_Point coordinates(GePoint3dCR point) {
    require(std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z), "Invalid structural member coordinates.");
    return {point.x, point.y, point.z};
}
}  // namespace

MemberInventory readMemberInventory(BPProjectR project, const std::vector<model::LevelRecord> &levels) {
    using namespace PBBim::PBBimStruct;
    BPDataList rows;
    require(BPDataUtil::getAllDataFromProject(rows, project) == P3DStatus::SUCCESS, "Cannot enumerate structural members.");
    MemberInventory result;
    for (const auto &row : rows) {
        if (!row.get() || std::string_view(row->getSchemaName().c_str()) != PBM_SCHEMA_STRUCTMODEL)
            continue;
        const auto className = row->getClassName();
        const std::string_view type(className.c_str());
        const int kind = type == PBM_CLASS_STRUCTCOLUMN  ? BR_COLUMN
                         : type == PBM_CLASS_STRUCTBEAM  ? BR_BEAM
                         : type == PBM_CLASS_STRUCTBRACE ? BR_BRACE
                                                         : 0;
        if (!kind)
            continue;
        const auto key = row->getDataKey();
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto *member = dynamic_cast<PBStructMbrRS *>(object.get());
        auto *bar = dynamic_cast<PBBimCoreModel::PBBarElement *>(object.get());
        require(key.isValid() && member && bar, "Cannot inspect structural member.");
        auto *brace = dynamic_cast<PBStructBrace *>(object.get());
        require(kind != BR_BRACE || brace, "Invalid brace record.");
        const bool independent = brace && isIndependentBrace(*brace);
        model::MemberAxis axis{kind, findStoreyIndex(*member, levels), coordinates(bar->GetStartPoint()),
                               coordinates(bar->GetEndPoint())};
        const bool marked = (kind != BR_BRACE || independent) && isGeneratedFrameMember(*bar);
        const bool arc = bar->IsArc();
        const auto middle = arc ? coordinates(bar->GetMiddlePoint()) : BR_Point{};
        result.emplace(key, MemberSnapshot{bar->getGuid().c_str(), axis, arc, independent, marked, middle});
    }
    return result;
}

BR_Key verifiedInstanceKey(BPProjectR project, const MemberIdentity &identity) {
    auto object = BPObjectExtensionManager::Get().getBPObject(project, identity.key);
    require(object.get() && identity.guid == object->getGuid().c_str(), "Instance was deleted, undone or replaced.");
    return toBusinessKey(identity.key);
}

void removeMembers(BPProjectR project, const MemberInventory &all, const std::vector<BPDataKey> &keys, bool rebuild) {
    const std::set<BPDataKey> removing(keys.begin(), keys.end());
    for (const auto &key : keys) {
        auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
        auto *member = dynamic_cast<PBObject *>(object.get());
        const auto &before = all.at(key);
        require(member && before.guid == member->getGuid().c_str(), "Member identity changed before deletion.");
        if (rebuild)
            require(before.marked && isGeneratedFrameMember(*member), "Frame marker changed before rebuilding.");
        if (!rebuild || before.axis.kind == BR_BRACE) {
            auto *brace = dynamic_cast<PBBim::PBBimStruct::PBStructBrace *>(object.get());
            require(brace && isIndependentBrace(*brace), "Cannot remove a truss brace.");
        }
        require(object->deleteFromProject(project) == P3DStatus::SUCCESS && !BPDataUtil::getDataByKey(key, project).get(),
                "Cannot remove selected structural member.");
    }
    for (const auto &[key, before] : all) {
        if (!removing.count(key))
            require(BPDataUtil::getDataByKey(key, project).get(), "Removal affected another structural member.");
    }
}

void removeGeneratedFrame(BPProjectR project, const MemberInventory &inventory) {
    std::vector<BPDataKey> keys;
    for (int kind : {BR_BRACE, BR_BEAM, BR_COLUMN})
        for (const auto &[key, member] : inventory)
            if (member.marked && member.axis.kind == kind)
                keys.push_back(key);
    if (!keys.empty())
        removeMembers(project, inventory, keys, true);
}

}  // namespace br::kit
