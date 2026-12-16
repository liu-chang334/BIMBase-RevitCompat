/**
 * @file TransactionApi.cpp
 * @brief 事务生命周期、会话所有权、ABI 布局检查和错误诊断。
 */
#include "abi/ApiCall.h"

#ifndef _M_X64
#error The BIMBase native bridge requires x64.
#endif
static_assert(sizeof(BR_Session) == 8 && sizeof(BR_Id) == 8 && sizeof(wchar_t) == 2);
static_assert(sizeof(BR_Point) == 24 && sizeof(BR_Key) == 16);
static_assert(alignof(BR_Point) == 8 && offsetof(BR_Point, x) == 0 && offsetof(BR_Point, y) == 8 && offsetof(BR_Point, z) == 16);
static_assert(sizeof(BR_Curve) == 80 && offsetof(BR_Curve, start) == 8 && offsetof(BR_Curve, end) == 32 &&
              offsetof(BR_Curve, point_on_arc) == 56);
static_assert(sizeof(BR_Level) == 32 && offsetof(BR_Level, id) == 0 && offsetof(BR_Level, elevation) == 8 &&
              offsetof(BR_Level, height) == 16 && offsetof(BR_Level, floor_number) == 24);
static_assert(sizeof(BR_FamilySymbol) == 72 && offsetof(BR_FamilySymbol, family_name) == 32 && offsetof(BR_FamilySymbol, width) == 56);
static_assert(sizeof(BR_BraceOptions) == 40 && offsetof(BR_BraceOptions, start_offset) == 24);
static_assert(sizeof(BR_BracePreview) == 16);

namespace br::abi {
// 仅宿主 UI 线程在调用保护范围内读写。
static std::unique_ptr<StructuralTransaction> activeSession;

thread_local char diagnostic[1024];
thread_local bool inCall = false;

StructuralTransaction &requireSession(BR_Session token) {
    require(activeSession && activeSession->token() == token, "Invalid or expired transaction.");
    return *activeSession;
}
}  // namespace br::abi

using br::require;
using br::abi::activeSession;
using br::abi::diagnostic;
using br::abi::invokeApi;
using br::abi::invokeWrite;
using br::abi::requireSession;
using br::abi::StructuralTransaction;

extern "C" {

const char *br_last_error() noexcept { return diagnostic; }

int32_t br_begin(int32_t abi, const char *name, BR_Session *handle, int32_t *levels, int32_t *familySymbolCount) noexcept {
    return invokeApi([&] {
        // v3 增加曲线放置，v4 增加标高，v5 增加轴线，v6 增加点式放置。保留旧版目录语义。
        require(abi >= 2 && abi <= BR_ABI_VERSION, "Incompatible BIMBase.Revit.Native ABI.");
        require(name && *name && handle && levels && familySymbolCount, "Missing transaction name or output.");
        require(!activeSession, "Close the previous transaction before starting another.");
        auto tx = std::make_unique<StructuralTransaction>(br::kit::requireEditableProject(), name, abi);
        require(tx->initialLevelCount() <= INT32_MAX && tx->familySymbols().size() <= INT32_MAX,
                "Catalog exceeds the ABI size limit.");
        *levels = static_cast<int32_t>(tx->initialLevelCount());
        *familySymbolCount = static_cast<int32_t>(tx->familySymbols().size());
        *handle = tx->token();
        activeSession = std::move(tx);
    });
}

int32_t br_commit(BR_Session token) noexcept {
    return invokeWrite(token, [](StructuralTransaction &tx) { tx.commit(); });
}

int32_t br_rollback(BR_Session token) noexcept {
    return invokeApi([&] { requireSession(token).rollBack(); });
}

int32_t br_close(BR_Session token) noexcept {
    return invokeApi([&] {
        requireSession(token);
        activeSession.reset();
    });
}

}  // extern "C"
