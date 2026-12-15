/**
 * @file BracesApi.cpp
 * @brief 支撑批处理的预览与确认。
 */
#include "abi/ApiCall.h"

using br::require;
using br::abi::invokeApi;
using br::abi::invokeWrite;
using br::abi::requireSession;
using br::abi::StructuralTransaction;

extern "C" {

int32_t br_preview_braces(BR_Session token, const BR_BraceOptions *options, BR_BracePreview *preview) noexcept {
    // A validation error in a preview must not poison the editable transaction.
    return invokeApi([&] {
        require(options && preview, "Missing brace options or preview.");
        *preview = requireSession(token).previewBraces(*options);
    });
}

int32_t br_stage_braces(BR_Session token, BR_Id id) noexcept {
    return invokeWrite(token, [&](StructuralTransaction &tx) { tx.stageBraces(id); });
}

}  // extern "C"
