/**
 * @file SessionId.h
 * @brief 为当前进程的会话和临时对象分配唯一 ID。
 */
#pragma once
#include "bimbase_revit.h"
#include "core/Validation.h"

namespace br {

/**
 * @brief 为会话、目录条目、构件草稿或支撑预览分配递增标识。
 * @pre 仅在 BIMBase 主线程调用。
 * @return 进程内分配的正整数 ID，不能作为工程业务键保存。
 * @throws std::runtime_error 标识空间已耗尽。
 */
inline BR_Id allocateSessionId() {
    static BR_Id id = 0;
    require(id < INT64_MAX, "Session ID space exhausted.");
    return ++id;
}

}  // namespace br
