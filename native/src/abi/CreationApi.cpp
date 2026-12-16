/**
 * @file CreationApi.cpp
 * @brief 临时矩形类型及按点或曲线创建的柱、梁和支撑。
 */
#include "abi/ApiCall.h"
#include "abi/CatalogConversion.h"

using br::require;
using br::abi::invokeWrite;
using br::abi::StructuralTransaction;

extern "C" {

int32_t br_rectangular_symbol(BR_Session token, int32_t category, int32_t width, int32_t height, BR_FamilySymbol *output) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(output, "Missing section output.");
        *output = br::abi::toAbiFamilySymbol(tx.getOrAddRectangularSymbol(category, width, height));
    });
}

int32_t br_new_column(BR_Session token, BR_Point point, BR_Id familySymbolId, BR_Id level, BR_Id *instance) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(instance, "Missing column ID output.");
        *instance = tx.createFamilyInstance(point, familySymbolId, level, BR_COLUMN, br::model::MemberLevelMode::ExplicitConstraints);
    });
}

int32_t br_new_family_instance_at_point(BR_Session token, BR_Point location, BR_Id familySymbolId, BR_Id level,
                                        int32_t structuralType, BR_Id *instance) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(instance, "Missing family instance ID output.");
        *instance = tx.createFamilyInstance(location, familySymbolId, level, structuralType);
    });
}

int32_t br_new_family_instance(BR_Session token, const BR_Curve *curve, BR_Id familySymbolId, BR_Id level, int32_t structuralType,
                               BR_Id *instance) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(curve && instance, "Missing family instance curve or ID output.");
        *instance = tx.createFamilyInstance(*curve, familySymbolId, level, structuralType);
    });
}

int32_t br_new_framing(BR_Session token, BR_Point start, BR_Point end, BR_Id familySymbolId, BR_Id level, int32_t kind,
                       BR_Id *instance) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(instance, "Missing framing ID output.");
        *instance = tx.createFamilyInstance(BR_Curve{BR_LINE, start, end, {}}, familySymbolId, level, kind,
                                            br::model::MemberLevelMode::ExplicitConstraints);
    });
}

}  // extern "C"
