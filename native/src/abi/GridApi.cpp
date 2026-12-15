/**
 * @file GridApi.cpp
 * @brief 单根轴线的 C ABI 入口。写入沿用事务的首次失败保护，属性读取不改变写入状态。
 */
#include "abi/ApiCall.h"

using br::require;
using br::abi::invokeApi;
using br::abi::invokeWrite;
using br::abi::requireSession;
using br::abi::StructuralTransaction;

extern "C" {

int32_t br_create_grid(BR_Session token, const BR_Curve *curve, BR_Id *grid) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(curve && grid, "Missing grid curve or ID output.");
        *grid = tx.createGrid(*curve);
    });
}

int32_t br_set_grid_name(BR_Session token, BR_Id grid, const wchar_t *name) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) {
        require(name, "Missing grid name.");
        tx.setGridName(grid, name);
    });
}

int32_t br_grid(BR_Session token, BR_Id grid, BR_Curve *curve, const wchar_t **name) noexcept {
    return invokeApi([&] {
        require(curve && name, "Missing grid curve or name output.");
        const auto &record = requireSession(token).grid(grid);
        *curve = record.curveInFeet();
        *name = record.name.c_str();
    });
}

}  // extern "C"
