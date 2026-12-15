/**
 * @file ApiCall.h
 * @brief C ABI 的主线程、重入、异常转换和写入失败处理。
 */
#pragma once
#include "application/StructuralTransaction.h"
#include "core/Validation.h"

namespace br::abi {

using application::StructuralTransaction;

// 所有导出文件共用 TransactionApi.cpp 中的唯一会话和线程诊断。
StructuralTransaction &requireSession(BR_Session token);
extern thread_local char diagnostic[1024];
extern thread_local bool inCall;

struct CallScope {
    CallScope() { inCall = true; }
    ~CallScope() { inCall = false; }
};

template <class Work> int32_t invokeApi(Work work, BR_Session writing = 0) noexcept {
    diagnostic[0] = 0;
    StructuralTransaction *pending = nullptr;
    try {
        require(!inCall, "Reentrant BIMBase bridge call.");
        CallScope scope;
        require(::GetCurrentThreadId() == BIMBase::FrameWork::BPAsynchronousUtil::getMainThreadID(),
                "Run this command on the BIMBase UI thread.");
        if (writing) {
            pending = &requireSession(writing);
            pending->requireWritable();
        }
        work();
        return BR_OK;
    } catch (const RollbackUnconfirmed &) {
        strcpy_s(diagnostic, "KIT could not confirm rollback. Inspect the project before retrying.");
        if (pending)
            pending->requireRecovery();
        return BR_ROLLBACK_UNCONFIRMED;
    } catch (const std::exception &error) {
        strncpy_s(diagnostic, error.what(), _TRUNCATE);
    } catch (CException *error) {
        if (error)
            error->Delete();
        strcpy_s(diagnostic, "MFC exception in BIMBase KIT.");
    } catch (...) {
        strcpy_s(diagnostic, "Unknown exception in BIMBase KIT.");
    }
    // 预览或查询失败不会阻止后续写操作。写入失败时保留原始诊断。
    if (pending)
        pending->recordWriteFailure(diagnostic);
    return BR_FAILED;
}

template <class Work> int32_t invokeWrite(BR_Session token, Work work) noexcept {
    return invokeApi([&] { work(requireSession(token)); }, token);
}

}  // namespace br::abi
