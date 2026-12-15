/**
 * @file DocumentApi.cpp
 * @brief 标高和族类型查询、构件参数、业务键及框架替换。
 */
#include "abi/ApiCall.h"
#include "abi/CatalogConversion.h"

using br::require;
using br::abi::invokeApi;
using br::abi::invokeWrite;
using br::abi::requireSession;
using br::abi::StructuralTransaction;

extern "C" {

int32_t br_level(BR_Session token, int32_t index, BR_Level *level) noexcept {
    return invokeApi([&] {
        auto &tx = requireSession(token);
        tx.requireActiveProject();
        require(level && index >= 0 && static_cast<size_t>(index) < tx.initialLevelCount(), "Invalid level index or output.");
        const auto i = static_cast<size_t>(index);
        *level =
            i < tx.levels().size() ? br::abi::toAbiLevel(tx.levels()[i]) : br::abi::toAbiLevel(tx.datums()[i - tx.levels().size()]);
    });
}

int32_t br_create_level(BR_Session token, double elevation, BR_Level *level) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(level, "Missing level output.");
        *level = br::abi::toAbiLevel(tx.createLevel(elevation));
    });
}

int32_t br_symbol(BR_Session token, int32_t index, BR_FamilySymbol *familySymbol) noexcept {
    return invokeApi([&] {
        auto &tx = requireSession(token);
        tx.requireActiveProject();
        require(familySymbol && index >= 0 && static_cast<size_t>(index) < tx.familySymbols().size(),
                "Invalid family symbol index or output.");
        *familySymbol = br::abi::toAbiFamilySymbol(tx.familySymbols()[index]);
    });
}

int32_t br_set_material(BR_Session token, BR_Id instance, int32_t material) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) { tx.setMaterial(instance, material); });
}

int32_t br_frame_count(BR_Session token, int32_t *count) noexcept {
    return invokeApi([&] {
        require(count, "Missing frame count.");
        *count = requireSession(token).generatedFrameCount();
    });
}

int32_t br_prepare_frame(BR_Session token, int32_t expected) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) { tx.prepareFrameReplacement(expected); });
}

int32_t br_set_level(BR_Session token, BR_Id instance, int64_t parameter, BR_Id level) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) { tx.setLevel(instance, parameter, level); });
}

int32_t br_set_offset(BR_Session token, BR_Id instance, int64_t parameter, double feet) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) { tx.setOffset(instance, parameter, feet); });
}

int32_t br_instance_key(BR_Session token, BR_Id instance, BR_Key *key) noexcept {
    return invokeApi([&] {
        require(key, "Missing business key output.");
        *key = requireSession(token).instanceKey(instance);
    });
}

}  // extern "C"
