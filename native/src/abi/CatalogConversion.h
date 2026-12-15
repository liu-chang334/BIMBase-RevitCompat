/**
 * @file CatalogConversion.h
 * @brief 将会话目录的毫米尺寸与原生业务键转换为 C ABI 结构体。
 */
#pragma once
#include "kit/ProjectCatalog.h"
#include "model/DatumLevel.h"

namespace br::abi {

inline BR_Level toAbiLevel(const model::LevelRecord &level) {
    return {level.id, level.elevationMm / model::kMillimetresPerFoot, level.heightMm / model::kMillimetresPerFoot, level.storeyNumber};
}

/// @brief 统一标高没有层高或物理层号，不引入虚构的结构楼层。
inline BR_Level toAbiLevel(const model::DatumLevel &datum) { return {datum.id, datum.elevationMm / model::kMillimetresPerFoot, 0, 0}; }

/// @brief 名称指针借用事务中的字符串，调用方应在关闭会话前复制。
inline BR_FamilySymbol toAbiFamilySymbol(const kit::FamilySymbolRecord &symbol) {
    const auto key = symbol.sectionKey.isValid() ? kit::toBusinessKey(symbol.sectionKey) : BR_Key{};
    return {symbol.id,
            symbol.familyId,
            key,
            symbol.familyName.c_str(),
            symbol.name.c_str(),
            symbol.category,
            symbol.widthMm / model::kMillimetresPerFoot,
            symbol.heightMm / model::kMillimetresPerFoot};
}

}  // namespace br::abi
