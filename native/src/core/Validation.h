/**
 * @file Validation.h
 * @brief 各层共用的条件检查和回滚异常。
 */
#pragma once
#include <stdexcept>

namespace br {

/**
 * @brief 检查桥接层和建模层共同使用的调用约束。
 * @param[in] condition 必须满足的条件。
 * @param[in] message 条件不满足时向调用方报告的诊断。
 * @throws std::runtime_error 条件为假。
 */
inline void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

/// @brief 无法确认工程已恢复时抛出，桥接层据此返回 BR_ROLLBACK_UNCONFIRMED。
struct RollbackUnconfirmed {};

}  // namespace br
