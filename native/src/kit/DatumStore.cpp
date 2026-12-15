/**
 * @file DatumStore.cpp
 * @brief 使用统一标高模块读写 BPLevelData，独立核对工程数据和管理器缓存。
 */
#include "kit/DatumStore.h"
#include "kit/ProjectCatalog.h"
#include "core/Validation.h"

// KIT 工具头固定声明为模块导出。此翻译单元只消费 Release 导入库，不引入编辑器和 UI 头。
#include <BPLevelDataModule/BPLevelDataModuleUtil.h>
#undef BPLEVELDATA_EXPORT
#define BPLEVELDATA_EXPORT IMPORT_ATTRIBUTE
#include <BPLevelDataModule/BPLevelData.h>
#include <BPLevelDataModule/BPLevelDataManager.h>
#undef BPLEVELDATA_EXPORT

namespace br::kit {

using PBBim::BPLevelDataModule::BPLevelDataManager;

namespace {
using PBBim::BPLevelDataModule::BPLevelData;
using PBBim::BPLevelDataModule::BPLevelDataPtr;
constexpr auto kDatumClass = "BPLevelData";

/// @brief 直接解析工程行，避免仅用 addLevelData 更新过的内存对象证明写入成功。
StoredDatum readDatum(BPDataCR row) {
    BPLevelDataPtr value(new BPLevelData());
    require(value->initFromData(row) == P3DStatus::SUCCESS && value->getDataKey() == row.getDataKey(), "无法从工程记录还原统一标高。");
    StoredDatum result{value->getGuid().c_str(), value->getLevelName().c_str(), value->getLevel()};
    require(!result.guid.empty() && std::isfinite(result.elevationMm), "统一标高的 GUID 或高程无效。");
    return result;
}

/// @brief KIT 刷新接口不返回状态。按原名称查回缓存对象，再按键核对工程身份。
BPLevelDataManager &reloadDatums(BPProjectR project, const DatumSnapshot &original) {
    auto &manager = BPLevelDataManager::getInstace();
    manager.loadAllLevelData(project);
    for (const auto &entry : original) {
        // 同名历史数据只能按名称取回其中一条，完整性另由工程快照验证。
        const auto cached = manager.getLevelDataByName(project, PString(entry.second.name.c_str()));
        require(cached.get(), "标高管理器未能重新加载工程标高。");
        const auto found = original.find(cached->getDataKey());
        require(found != original.end() && found->second.name == entry.second.name &&
                    found->second.guid == cached->getGuid().c_str() && found->second.elevationMm == cached->getLevel(),
                "标高管理器缓存与工程标高不一致。");
    }
    return manager;
}
}  // namespace

DatumSnapshot readDatumSnapshot(BPProjectR project) {
    BPDataList rows;
    if (BPDataUtil::getDataFromSchemaName(rows, Utf8String(PBBIM_SCHEMA_COMMONDATA_OIPAYT), Utf8String(kDatumClass), project) !=
        P3DStatus::SUCCESS) {
        // 尚未创建过标高的工程可能没有注册该数据类。全表查询失败不能当作空目录。
        rows.clear();
        require(BPDataUtil::getAllDataFromProject(rows, project) == P3DStatus::SUCCESS, "无法查询工程统一标高。");
    }

    DatumSnapshot result;
    for (const auto &row : rows) {
        if (!row.get() || std::string_view(row->getSchemaName().c_str()) != PBBIM_SCHEMA_COMMONDATA_OIPAYT ||
            std::string_view(row->getClassName().c_str()) != kDatumClass)
            continue;
        const auto key = row->getDataKey();
        require(key.isValid() && result.emplace(key, readDatum(*row)).second, "统一标高业务键无效或重复。");
    }
    return result;
}

void verifyDatumSnapshot(BPProjectR project, const DatumSnapshot &original) {
    require(readDatumSnapshot(project) == original, "统一标高目录已变化，请重新打开事务。");
}

void insertDatums(BPProjectR project, const DatumSnapshot &original, const std::vector<model::DatumLevel> &datums,
                  bool &writeAttempted) {
    const auto handle = project.getProjectHandle();
    auto &manager = reloadDatums(project, original);
    auto expected = original;
    std::set<std::string> guids;
    for (const auto &entry : original)
        guids.insert(entry.second.guid);

    for (size_t i = original.size(); i < datums.size(); ++i) {
        const auto &datum = datums[i];
        const PString name(datum.name.c_str());
        require(!manager.getLevelDataByName(project, name).get() && !manager.getLevelDataByLevel(project, datum.elevationMm).get(),
                "标高管理器中已有相同名称或高程。");
        require(!requireActiveProject(handle).isReadOnly(), "工程已变为只读。");
        writeAttempted = true;
        require(manager.addLevelData(project, datum.elevationMm, name, false) == P3DStatus::SUCCESS, "KIT 创建统一标高失败。");
        // 创建会同步通知监听器，继续访问工程和全局管理器之前重新解析句柄。
        require(!requireActiveProject(handle).isReadOnly(), "标高写入后工程已变为只读。");

        // 缓存提供新业务键。最后从工程重新枚举并比对，防止覆盖旧记录、漏写或缓存假成功。
        const auto created = manager.getLevelDataByName(project, name);
        require(created.get() && created->getDataKey().isValid(), "未取得新统一标高的业务键。");
        const std::string guid = created->getGuid().c_str();
        require(!guid.empty() && guids.insert(guid).second && created->getLevelName() == name &&
                    std::abs(created->getLevel() - datum.elevationMm) <= model::kGeometryToleranceMm,
                "新增统一标高的身份、名称或高程不符。");
        require(expected.emplace(created->getDataKey(), StoredDatum{guid, datum.name, created->getLevel()}).second,
                "新增统一标高占用了已有业务键。");
    }
    require(readDatumSnapshot(project) == expected, "工程中的统一标高与本次写入结果不符。");
}

void verifyDatumRollback(BPProjectR project, const DatumSnapshot &original, const std::vector<model::DatumLevel> &datums) {
    auto &manager = reloadDatums(project, original);
    verifyDatumSnapshot(project, original);
    for (size_t i = original.size(); i < datums.size(); ++i)
        require(!manager.getLevelDataByName(project, PString(datums[i].name.c_str())).get(), "撤销后仍有暂存标高残留。");
}

}  // namespace br::kit
