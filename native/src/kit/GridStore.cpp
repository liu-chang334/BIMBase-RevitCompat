/**
 * @file GridStore.cpp
 * @brief 在默认轴网模型中保存独立的 PBAxisElement，并从工程数据和图形两侧校验结果。
 */
#include "kit/GridStore.h"
#include "kit/AxisGeometry.h"
#include "kit/ProjectCatalog.h"
#include "core/Validation.h"

// PBAxisElement 依赖公共轴网模块的 PBCOMMOMAXIS_EXPORT，不能只包含 PBBimCoreAPI.h。
#include <PBCommonAxisManager/PBCommonAxisManagerDef.h>
#include <PBBimCore/PBAxisElement.h>
#include <PBBimCore/PBAxisModelManager.h>

namespace br::kit {
namespace {

/// @brief 以管理器提供的模型为候选，重新解析当前工程中的模型记录，不调用可能创建模型的入口。
void captureAxisModel(BPProjectR project, GridSnapshot &snapshot) {
    const auto candidate = PBModelInfoManager::Get().GetAxisModelInfo();
    require(candidate.get() && candidate->GetModelId().isValid(), "工程没有可用的轴网模型。");
    snapshot.modelId = candidate->GetModelId();
    auto *element = BPModelElementManager::getInstance().getModelElementByModelId(project, snapshot.modelId);
    require(element && element->getDataKey().isValid(), "轴网模型没有有效的工程业务键。");
    snapshot.modelKey = element->getDataKey();
    require(!candidate->getDataKey().isValid() || candidate->getDataKey() == snapshot.modelKey, "轴网模型与当前工程不符。");
    const auto row = BPDataUtil::getDataByKey(snapshot.modelKey, project);
    const auto info = row.get() ? PBModelInfo::Create(*row) : PBModelInfoPtr();
    require(info.get() && info->GetModelType() == PBModelType::Axis && info->GetModelId() == snapshot.modelId,
            "无法从工程记录确认轴网模型。");

    const auto target = project.getModelById(snapshot.modelId);
    const auto *entities = target.get() ? target->getGraphicEntitys() : nullptr;
    require(entities, "无法读取轴网模型中的图形。");
    for (const auto &entity : *entities)
        if (entity.get())
            snapshot.graphics.insert(entity->getEntityId());
}

bool isGrid(BPDataCR row) {
    return std::string_view(row.getSchemaName().c_str()) == PBM_SCHEMA_COREMODEL &&
           std::string_view(row.getClassName().c_str()) == PBM_CLASS_AXIS;
}

/// @brief 直接从工程行还原，避免使用原写入对象或轴网管理器的缓存证明写入成功。
PBAxisElementPtr deserializeGrid(BPDataCR row) {
    PBAxisElementPtr axis(new PBAxisElement());
    require(axis->initFromData(row) == P3DStatus::SUCCESS && axis->getDataKey() == row.getDataKey(), "无法从工程记录还原轴线。");
    return axis;
}

PBAxisElementPtr loadGrid(BPProjectR project, const GridIdentity &identity) {
    const auto row = BPDataUtil::getDataByKey(identity.key, project);
    require(row.get() && isGrid(*row) && row->getDataKey() == identity.key, "轴线已删除、撤销或被替换。");
    auto axis = deserializeGrid(*row);
    require(!identity.guid.empty() && identity.guid == axis->getGuid().c_str(), "轴线身份已变化。");
    return axis;
}

/// @brief 读取不含引线的绝对坐标基线。弧长中点区分具有相同端点的不同弧段。
BR_Curve readCurve(PBAxisElementCR axis) {
    auto baseline = axis.GetBaseLine();
    GePoint3d start, end;
    require(baseline.get() && baseline->getStartEndPoint(start, end) && start.isValidNum() && end.isValidNum() &&
                std::abs(start.z - end.z) <= model::kGeometryToleranceMm,
            "无法读取有效的水平轴线基线。");
    const double chord = std::hypot(start.x - end.x, start.y - end.y);
    require(std::isfinite(chord) && chord > model::kGeometryToleranceMm, "轴线基线的端点距离无效。");
    BR_Curve result{BR_LINE, {start.x, start.y, start.z}, {end.x, end.y, end.z}, {}};
    if (axis.IsArc()) {
        const auto *arc = baseline->getEllipseCP();
        require(arc && arc->isValidNum() && arc->isValidGeom() && arc->isCircle(), "轴线圆弧几何无效。");
        const auto middle = arc->getPointByProportPara(0.5);
        require(middle.isValidNum() && std::abs(start.z - middle.z) <= model::kGeometryToleranceMm, "轴线圆弧不在水平面上。");
        result.kind = BR_ARC;
        result.point_on_arc = {middle.x, middle.y, middle.z};
    } else {
        require(baseline->getSegmentCP(), "直线轴线基线并非线段。");
    }
    return result;
}

/// @brief 轴头由原生轴线本身生成，不创建额外标注，也不修改独立楼层轴网。
PBAxisElementPtr makeGrid(const model::GridDraft &draft) {
    PBAxisElementPtr axis(new PBAxisElement());
    const auto &curve = draft.curveMm;
    const auto start = toKitPoint(curve.start);
    const bool arc = curve.kind == BR_ARC;
    auto middle = arc ? toKitPoint(curve.point_on_arc) : start;
    require(axis->SetStartEndMiddle(start, toKitPoint(curve.end), middle, arc) == P3DStatus::SUCCESS, "KIT 无法设置轴线基线。");
    axis->SetName(PString(draft.name.c_str()));
    axis->SetPartName(PString(L""));
    axis->SetSubName(PString(L""));
    axis->SetDisplayMode(0);  // 清除半轴、隐藏、斜引线等显示位。
    axis->SetShowAxisFlag(true);
    axis->SetShowAxisNoteFlag(true);
    axis->SetHalfAxisFlag(false);
    axis->SetShowAnnoationS(true);
    axis->SetShowAnnoationE(true);
    return axis;
}

bool samePoint(BR_Point actual, BR_Point expected) {
    return std::hypot(actual.x - expected.x, actual.y - expected.y, actual.z - expected.z) <= model::kGeometryToleranceMm;
}

}  // namespace

GridSnapshot readGridSnapshot(BPProjectR project) {
    GridSnapshot result;
    captureAxisModel(project, result);
    BPDataList rows;
    if (BPDataUtil::getDataFromSchemaName(rows, Utf8String(PBM_SCHEMA_COREMODEL), Utf8String(PBM_CLASS_AXIS), project) !=
        P3DStatus::SUCCESS) {
        // 尚无轴线时可能未注册该类。全表读取失败不能视为没有占用轴号。
        rows.clear();
        require(BPDataUtil::getAllDataFromProject(rows, project) == P3DStatus::SUCCESS, "无法读取工程轴号目录。");
    }
    for (const auto &row : rows) {
        if (!row.get() || !isGrid(*row))
            continue;
        const auto axis = deserializeGrid(*row);
        StoredGrid record{axis->getGuid().c_str(), axis->GetName().c_str(), axis->GetShowName().c_str()};
        const auto key = row->getDataKey();
        require(key.isValid() && result.grids.emplace(key, std::move(record)).second, "轴线业务键无效或重复。");
    }
    return result;
}

void verifyGridSnapshot(BPProjectR project, const GridSnapshot &original) {
    const auto current = readGridSnapshot(project);
    require(current.modelId == original.modelId && current.modelKey == original.modelKey && current.grids == original.grids &&
                current.graphics == original.graphics,
            "工程轴网模型、轴号目录或绑定图形与预期不符。");
}

std::vector<GridIdentity> insertGrids(BPProjectR project, const GridSnapshot &original,
                                      const std::vector<model::GridDraft> &drafts, bool &writeAttempted) {
    const auto handle = project.getProjectHandle();
    verifyGridSnapshot(requireActiveProject(handle), original);
    require(!requireActiveProject(handle).isReadOnly(), "轴线写入前工程已变为只读。");
    // 仅在撤销组内查询默认模型。若 KIT 初始化了其他模型，不向该模型写入。
    writeAttempted = true;
    auto manager = PBAxisModelManager::get();
    auto *target = manager.getDefaultAxisModel(project);
    requireActiveProject(handle);
    require(target && target->getBPProject() == &project && target->getModelId() == original.modelId,
            "工程默认轴网与暂存时的轴网模型不一致。");

    std::vector<GridIdentity> result;
    result.reserve(drafts.size());
    std::set<std::string> guids;
    for (const auto &entry : original.grids)
        guids.insert(entry.second.guid);
    for (const auto &draft : drafts) {
        const auto axis = makeGrid(draft);
        require(!requireActiveProject(handle).isReadOnly(), "轴线写入前工程已变为只读。");
        require(axis->addToProject(project, original.modelId) == P3DStatus::SUCCESS, "KIT 无法向默认轴网模型添加轴线。");
        require(!requireActiveProject(handle).isReadOnly(), "轴线写入后工程已变为只读。");
        GridIdentity identity{axis->getDataKey(), axis->getGuid().c_str()};
        require(identity.key.isValid() && !original.grids.count(identity.key) && !identity.guid.empty() &&
                    guids.insert(identity.guid).second,
                "新增轴线的业务键或 GUID 无效或被占用。");
        result.push_back(std::move(identity));
    }
    return result;
}

void verifyInsertedGrids(BPProjectR project, const GridSnapshot &original, const std::vector<model::GridDraft> &drafts,
                         const std::vector<GridIdentity> &identities) {
    require(drafts.size() == identities.size(), "新增轴线身份数与草稿数不符。");
    auto expected = original;
    for (size_t i = 0; i < drafts.size(); ++i) {
        const auto &identity = identities[i];
        const auto &draft = drafts[i];
        const auto axis = loadGrid(project, identity);
        require(axis->IsShowAxis() && axis->IsShowAxisNote() && axis->GetShowAnnoationS() && axis->GetShowAnnoationE(),
                "轴线或轴头显示设置未保存。");
        const auto actual = readCurve(*axis);
        const auto &curve = draft.curveMm;
        require(actual.kind == curve.kind && samePoint(actual.start, curve.start) && samePoint(actual.end, curve.end) &&
                    (curve.kind == BR_LINE || samePoint(actual.point_on_arc, curve.point_on_arc)),
                "轴线类型、定位或弧段走向与输入不符。");
        // Name 对应主轴号，宿主格式化的组合显示名独立核对，不能假设二者始终相同。
        const std::wstring showName = axis->GetShowName().c_str();
        require(draft.name == axis->GetName().c_str() && !showName.empty(), "写入的主轴号不符或轴头文字为空。");
        require(expected.grids.emplace(identity.key, StoredGrid{identity.guid, draft.name, showName}).second,
                "新增轴线业务键重复。");
        std::set<BPEntityId> ids;
        require(BPDataUtil::getAllBindingEntityFromData(ids, identity.key, &project) == P3DStatus::SUCCESS && !ids.empty(),
                "轴线没有绑定图形。");
        for (const auto &id : ids)
            require(id.isValid() && expected.graphics.insert(id).second, "轴线图形无效或与已有图形重复。");
    }
    // 预期图形必须全部落在原轴网模型内，原轴线和图形也不能被新增操作覆盖。
    verifyGridSnapshot(project, expected);
}

model::GridDraft readGrid(BPProjectR project, const GridIdentity &identity) {
    const auto axis = loadGrid(project, identity);
    return {readCurve(*axis), axis->GetName().c_str()};
}

}  // namespace br::kit
