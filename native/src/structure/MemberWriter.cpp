#include "Model.h"

namespace br {
using namespace PBBim::PBBimStruct;

constexpr auto FrameProperty = L"CreateBeamsColumnsBraces.Frame";

bool independentBrace(PBStructBrace& brace) {
    PBStructTrussPtr truss;
    return !brace.GetRelatedTruss(truss) || !truss.get();
}

bool isFrameMember(const PBObject& object) {
    const auto properties = object.GetUserPropertySet();
    if (!properties.get())
        return false;
    const auto found = properties->m_mapValue.find(CString(FrameProperty));
    if (found == properties->m_mapValue.end() || !found->second.get())
        return false;
    const CString identity(object.getGuid().c_str());
    const auto value = found->second->GetValue();
    return !identity.IsEmpty() && value.GetType() == PBUserPropertyCell::Type::String && value.GetString() == identity;
}

static void markFrameMember(PBObject& object) {
    const CString identity(object.getGuid().c_str());
    if (identity.IsEmpty())
        throw std::runtime_error("BIMBase 尚未分配构件标识，无法保存重建记录。");
    auto properties = object.GetUserPropertySet();
    if (!properties.get())
        properties = PBUserPropertySet::Create();
    const auto group = static_cast<int>(properties->m_vctGroupName.size());
    properties->m_vctGroupName.emplace_back(L"快速框架模型");
    properties->m_mapValue.emplace(CString(FrameProperty),
        PBUserPropertyValuePtr(new PBUserPropertyValue(PBUserPropertyCell(identity), group, 0)));
    object.SetUserPropertySet(properties);
}

namespace {
auto explicitMaterial(int material) {
    using Type = PBStructMaterial::MaterialType;
    switch (material) {
    case BR_C30: return std::pair{Type::Concrete, 30};
    case BR_C40: return std::pair{Type::Concrete, 40};
    case BR_C50: return std::pair{Type::Concrete, 50};
    case BR_Q235: return std::pair{Type::Steel, 235};
    case BR_Q355: return std::pair{Type::Steel, 355};
    default: throw std::invalid_argument("请选择有效的材料。");
    }
}

void setMaterial(PBStructMbrRS& object, int material) {
    if (material == BR_FOLLOW_STOREY) {
        object.ClearMaterial2();
        object.SetMaterialSameAsFloor(TRUE);
        return;
    }
    const auto [type, grade] = explicitMaterial(material);
    // KIT 2027 returns false even when it writes the material relationship.
    // Verify the saved relationship instead of using the return value.
    object.SetMaterialTypeAndGradeIfSameFloor(type, grade, false);
}

void verifyMaterial(PBStructMbrRS& object, int material) {
    if (material == BR_FOLLOW_STOREY) {
        if (!object.IfMaterialSameAsFloor())
            throw std::runtime_error("随楼层材料设置未保存。");
        return;
    }
    auto [type, grade] = explicitMaterial(material);
    const auto expected = std::pair{type, grade};
    bool sameFloor = false;
    if (!object.GetMaterialTypeAndGradeIfSameFloor(type, grade, sameFloor) ||
        sameFloor || std::pair{type, grade} != expected)
        throw std::runtime_error("保存后的材料等级与所选等级不一致。");
}

GePoint3d toPoint(BR_Point point) {
    return GePoint3d::create(point.x, point.y, point.z);
}

bool samePoint(GePoint3dCR actual, BR_Point expected) {
    return std::hypot(actual.x - expected.x, actual.y - expected.y, actual.z - expected.z) <= 0.01;
}

template<class T>
std::string verifyMember(BPProjectR project, BPDataKeyCR key, BR_Point start, BR_Point end,
                  const ProfilePtr& profile, int material, bool managed) {
    auto persisted = BPObjectExtensionManager::Get().getBPObject(project, key);
    auto* saved = dynamic_cast<T*>(persisted.get());
    if (!saved || !samePoint(saved->GetStartPoint(), start) || !samePoint(saved->GetEndPoint(), end))
        throw std::runtime_error("保存后的构件定位与输入不一致。");
    if (managed && !isFrameMember(*saved))
        throw std::runtime_error("BIMBase 未能保存框架构件的重建标记。");
    if (profile.get()) {
        Profile relatedSection;
        if (saved->GetRelatedSectionProfile(relatedSection, &project) != P3DStatus::SUCCESS ||
            relatedSection.getDataKey() != profile->getDataKey())
            throw std::runtime_error("保存后的构件截面与所选截面不一致。");
    }
    if (material >= 0)
        verifyMaterial(*saved, material);

    std::set<BPEntityId> ids;
    BPDataUtil::getAllBindingEntityFromData(ids, key, &project);
    for (const auto& id : ids) {
        auto entity = project.getEntityById(id);
        GeRange3d range;
        if (entity.get() && entity->calculateRange(range) == P3DStatus::SUCCESS &&
            std::isfinite(range.low.z) && std::isfinite(range.high.z) && range.high.z > range.low.z)
            return saved->getGuid().c_str();
    }
    throw std::runtime_error("保存后的构件没有有效的三维图形。");
}

template<class T>
void addMember(BPProjectR project, T& object, Member& member, PBStorey& storey,
               const ProfilePtr& profile, int material, bool managed) {
    object.SetPosition(toPoint(member.start), toPoint(member.end));
    object.SetMbrFloorNo(storey.GetPhysicalStoreyNum());
    object.SetTmpRelatedSectionProfile(*profile);
    object.SetProfileKey(profile->getDataKey());
    object.SetMaterialSameAsFloor(TRUE);
    if (object.addToPBProject(project, storey) != SUCCESS)
        throw std::runtime_error("BIMBase 无法将构件添加到所选结构楼层。");
    member.key = object.getDataKey();
    require(member.key.isValid(), "KIT did not assign a business key.");
    if (material != BR_FOLLOW_STOREY || managed) {
        // The SDK needs the member's persisted key to write its material relation.
        auto persisted = BPObjectExtensionManager::Get().getBPObject(project, object.getDataKey());
        auto* saved = dynamic_cast<T*>(persisted.get());
        if (!saved)
            throw std::runtime_error("BIMBase 无法读取刚生成的构件。");
        if (material != BR_FOLLOW_STOREY)
            setMaterial(*saved, material);
        if (managed)
            markFrameMember(*saved);
        if (saved->replaceInProject(project, true) != P3DStatus::SUCCESS)
            throw std::runtime_error("BIMBase 无法保存构件参数。");
    }
    member.guid = verifyMember<T>(project, member.key, member.start, member.end, profile, material, managed);
}

template <class T> void create(BPProjectR project, PBStorey &floor, const ProfilePtr &profile, Member &member, bool mark) {
    // STRUCTMODEL_CREATE returns a raw T*. Keep a KIT reference until the write completes.
    BPRefCountedPtr<T> object = T::Create();
    require(object.get(), "KIT could not create a structural member.");
    if constexpr (std::is_same_v<T, PBStructColumn>)
        object->SetHeight(member.end.z - member.start.z);
    addMember(project, *object, member, floor, profile, member.material, mark);
}
}  // namespace

void insertMember(BPProjectR project, PBStorey &floor, const ProfilePtr &profile, Member &member, bool mark) {
    switch (member.kind) {
    case BR_COLUMN: return create<PBStructColumn>(project, floor, profile, member, mark);
    case BR_BEAM: return create<PBStructBeam>(project, floor, profile, member, mark);
    case BR_BRACE: return create<PBStructBrace>(project, floor, profile, member, mark);
    default: throw std::invalid_argument("Unsupported structural member.");
    }
}

void editBrace(BPProjectR project, BPDataKeyCR key, const ProfilePtr &profile, int material) {
    auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
    auto *brace = dynamic_cast<PBStructBrace *>(object.get());
    require(brace && independentBrace(*brace), "Selected brace is no longer independent.");
    const bool marked = isFrameMember(*brace);
    const auto a = brace->GetStartPoint();
    const auto b = brace->GetEndPoint();
    if (profile.get()) {
        require(brace->SetRelatedSectionProfile(*profile, project) == P3DStatus::SUCCESS, "Cannot change brace profile.");
        brace->SetTmpRelatedSectionProfile(*profile);
        brace->SetProfileKey(profile->getDataKey());
    }
    if (material >= 0)
        setMaterial(*brace, material);
    require(brace->replaceInProject(project, true) == P3DStatus::SUCCESS, "Cannot save brace properties.");
    verifyMember<PBStructBrace>(project, key, {a.x, a.y, a.z}, {b.x, b.y, b.z}, profile, material, marked);
}
}  // namespace br
