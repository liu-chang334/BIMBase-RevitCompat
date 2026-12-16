/**
 * @file MemberWriter.cpp
 * @brief 写入构件，关联截面和材料，回读几何、关系和重建标记。
 */
#include "kit/MemberStore.h"
#include "kit/AxisGeometry.h"
#include "core/Validation.h"

namespace br::kit {

using namespace PBBim::PBBimStruct;

constexpr auto kFrameProperty = L"CreateBeamsColumnsBraces.Frame";

bool isIndependentBrace(PBStructBrace &brace) {
    PBStructTrussPtr truss;
    return !brace.GetRelatedTruss(truss) || !truss.get();
}

bool isGeneratedFrameMember(const PBObject &object) {
    const auto properties = object.GetUserPropertySet();
    if (!properties.get())
        return false;
    const auto found = properties->m_mapValue.find(CString(kFrameProperty));
    if (found == properties->m_mapValue.end() || !found->second.get())
        return false;
    const CString identity(object.getGuid().c_str());
    const auto value = found->second->GetValue();
    return !identity.IsEmpty() && value.GetType() == PBUserPropertyCell::Type::String && value.GetString() == identity;
}

static void markGeneratedFrameMember(PBObject &object) {
    const CString identity(object.getGuid().c_str());
    if (identity.IsEmpty())
        throw std::runtime_error("BIMBase 尚未分配构件标识，无法保存重建记录。");
    auto properties = object.GetUserPropertySet();
    if (!properties.get())
        properties = PBUserPropertySet::Create();
    const auto group = static_cast<int>(properties->m_vctGroupName.size());
    properties->m_vctGroupName.emplace_back(L"快速框架模型");
    properties->m_mapValue.emplace(CString(kFrameProperty),
                                   PBUserPropertyValuePtr(new PBUserPropertyValue(PBUserPropertyCell(identity), group, 0)));
    object.SetUserPropertySet(properties);
}

namespace {
auto materialProperties(int material) {
    using Type = PBStructMaterial::MaterialType;
    switch (material) {
    case BR_C30:
        return std::pair{Type::Concrete, 30};
    case BR_C40:
        return std::pair{Type::Concrete, 40};
    case BR_C50:
        return std::pair{Type::Concrete, 50};
    case BR_Q235:
        return std::pair{Type::Steel, 235};
    case BR_Q355:
        return std::pair{Type::Steel, 355};
    default:
        throw std::invalid_argument("请选择有效的材料。");
    }
}

void setMaterial(PBStructMbrRS &object, int material) {
    if (material == BR_FOLLOW_STOREY) {
        object.ClearMaterial2();
        object.SetMaterialSameAsFloor(TRUE);
        return;
    }
    const auto [type, grade] = materialProperties(material);
    // KIT 2027 returns false even when it writes the material relationship.
    // Verify the saved relationship instead of using the return value.
    object.SetMaterialTypeAndGradeIfSameFloor(type, grade, false);
}

void verifyMaterial(PBStructMbrRS &object, int material) {
    if (material == BR_FOLLOW_STOREY) {
        if (!object.IfMaterialSameAsFloor())
            throw std::runtime_error("随楼层材料设置未保存。");
        return;
    }
    auto [type, grade] = materialProperties(material);
    const auto expected = std::pair{type, grade};
    bool sameFloor = false;
    if (!object.GetMaterialTypeAndGradeIfSameFloor(type, grade, sameFloor) || sameFloor || std::pair{type, grade} != expected)
        throw std::runtime_error("保存后的材料等级与所选等级不一致。");
}

bool samePoint(GePoint3dCR actual, BR_Point expected) {
    return std::hypot(actual.x - expected.x, actual.y - expected.y, actual.z - expected.z) <= model::kGeometryToleranceMm;
}

template <class T>
std::string verifyStoredMember(BPProjectR project, BPDataKeyCR key, BR_Point start, BR_Point end, const SectionProfilePtr &profile,
                               int material, bool markForReplacement, const std::optional<BR_Point> &arcMidpoint = {},
                               const PBStorey *storey = nullptr) {
    auto persisted = BPObjectExtensionManager::Get().getBPObject(project, key);
    auto *saved = dynamic_cast<T *>(persisted.get());
    if (!saved || !samePoint(saved->GetStartPoint(), start) || !samePoint(saved->GetEndPoint(), end))
        throw std::runtime_error("保存后的构件定位与输入不一致。");
    if constexpr (std::is_same_v<T, PBStructColumn>) {
        // 几何端点与柱高、所属结构层分别保存，须核对业务数据，避免只生成正确的外观。
        require(storey && saved->GetMbrFloorNo() == storey->GetPhysicalStoreyNum(), "保存后的柱楼层与所选楼层不一致。");
        require(std::abs(saved->GetHeight() - (end.z - start.z)) <= model::kGeometryToleranceMm,
                "保存后的柱高与底顶约束不一致。");
        require(!std::string_view(saved->getGuid().c_str()).empty(), "保存后的柱缺少构件标识。");
    } else if constexpr (std::is_same_v<T, PBStructBeam>) {
        require(saved->IsArc() == arcMidpoint.has_value(), "保存后的梁轴线类型与输入不一致。");
        if (arcMidpoint) {
            // 两端相同的圆弧也可能弯向不同方向，按弧长一半处的点复核。
            auto baseline = saved->GetBaseLine();
            GeEllipse3d arc{};
            require(baseline.get() && baseline->getEllipse(arc) && arc.isCircle() &&
                        samePoint(arc.getPointByProportPara(0.5), *arcMidpoint),
                    "保存后的圆弧梁走向或弧度与输入不一致。");
        }
    }
    if (markForReplacement && !isGeneratedFrameMember(*saved))
        throw std::runtime_error("BIMBase 未能保存框架构件的重建标记。");
    if (profile.get()) {
        SectionProfile relatedSection;
        if (saved->GetRelatedSectionProfile(relatedSection, &project) != P3DStatus::SUCCESS ||
            relatedSection.getDataKey() != profile->getDataKey())
            throw std::runtime_error("保存后的构件截面与所选截面不一致。");
    }
    if (material >= 0)
        verifyMaterial(*saved, material);

    std::set<BPEntityId> ids;
    BPDataUtil::getAllBindingEntityFromData(ids, key, &project);
    for (const auto &id : ids) {
        auto entity = project.getEntityById(id);
        GeRange3d range;
        if (entity.get() && entity->calculateRange(range) == P3DStatus::SUCCESS && std::isfinite(range.low.z) &&
            std::isfinite(range.high.z) && range.high.z > range.low.z)
            return saved->getGuid().c_str();
    }
    throw std::runtime_error("保存后的构件没有有效的三维图形。");
}

template <class T>
MemberIdentity persistMember(BPProjectR project, T &object, const model::MemberDraft &member, PBStorey &storey,
                             const SectionProfilePtr &profile, bool markForReplacement) {
    const int material = member.material;
    const auto start = toKitPoint(member.start), end = toKitPoint(member.end);
    if (member.arcMidpoint) {
        auto middle = toKitPoint(*member.arcMidpoint);
        require(object.SetStartEndOrMiddle(start, end, true, middle) == P3DStatus::SUCCESS, "BIMBase 无法设置圆弧梁轴线。");
    } else {
        object.SetPosition(start, end);
    }
    object.SetMbrFloorNo(storey.GetPhysicalStoreyNum());
    object.SetTmpRelatedSectionProfile(*profile);
    object.SetProfileKey(profile->getDataKey());
    object.SetMaterialSameAsFloor(TRUE);
    if (object.addToPBProject(project, storey) != SUCCESS)
        throw std::runtime_error("BIMBase 无法将构件添加到所选结构楼层。");
    const auto key = object.getDataKey();
    require(key.isValid(), "KIT did not assign a business key.");
    if (material != BR_FOLLOW_STOREY || markForReplacement) {
        // The SDK needs the member's persisted key to write its material relation.
        auto persisted = BPObjectExtensionManager::Get().getBPObject(project, object.getDataKey());
        auto *saved = dynamic_cast<T *>(persisted.get());
        if (!saved)
            throw std::runtime_error("BIMBase 无法读取刚生成的构件。");
        if (material != BR_FOLLOW_STOREY)
            setMaterial(*saved, material);
        if (markForReplacement)
            markGeneratedFrameMember(*saved);
        if (saved->replaceInProject(project, true) != P3DStatus::SUCCESS)
            throw std::runtime_error("BIMBase 无法保存构件参数。");
    }
    return {key, verifyStoredMember<T>(project, key, member.start, member.end, profile, material, markForReplacement,
                                       member.arcMidpoint, &storey)};
}

template <class T>
MemberIdentity createMember(BPProjectR project, PBStorey &storey, const SectionProfilePtr &profile, const model::MemberDraft &member,
                            bool markForReplacement) {
    // STRUCTMODEL_CREATE returns a raw T*. Keep a KIT reference until the write completes.
    BPRefCountedPtr<T> object = T::Create();
    require(object.get(), "KIT could not create a structural member.");
    if constexpr (std::is_same_v<T, PBStructColumn>)
        object->SetHeight(member.end.z - member.start.z);
    return persistMember(project, *object, member, storey, profile, markForReplacement);
}
}  // namespace

MemberIdentity insertMember(BPProjectR project, PBStorey &storey, const SectionProfilePtr &profile, const model::MemberDraft &member,
                            bool markForReplacement) {
    switch (member.kind) {
    case BR_COLUMN:
        return createMember<PBStructColumn>(project, storey, profile, member, markForReplacement);
    case BR_BEAM:
        return createMember<PBStructBeam>(project, storey, profile, member, markForReplacement);
    case BR_BRACE:
        return createMember<PBStructBrace>(project, storey, profile, member, markForReplacement);
    default:
        throw std::invalid_argument("Unsupported structural member.");
    }
}

void updateBrace(BPProjectR project, BPDataKeyCR key, const SectionProfilePtr &profile, int material) {
    auto object = BPObjectExtensionManager::Get().getBPObject(project, key);
    auto *brace = dynamic_cast<PBStructBrace *>(object.get());
    require(brace && isIndependentBrace(*brace), "Selected brace is no longer independent.");
    const bool marked = isGeneratedFrameMember(*brace);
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
    verifyStoredMember<PBStructBrace>(project, key, {a.x, a.y, a.z}, {b.x, b.y, b.z}, profile, material, marked);
}

}  // namespace br::kit
