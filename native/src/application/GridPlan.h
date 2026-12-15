/**
 * @file GridPlan.h
 * @brief 一次事务内新建轴线的工程快照、名称索引和身份映射。
 */
#pragma once
#include "kit/GridStore.h"

namespace br::application {

/// @brief 会话 ID 只映射到草稿下标。提交后按同一下标取得对应的工程业务键和 GUID。
struct GridPlan {
    kit::GridSnapshot original;
    std::set<std::wstring> occupied;  ///< 已有主轴号、组合显示名和草稿主轴号。
    std::map<BR_Id, size_t> indices;
    std::vector<model::GridDraft> drafts;
    std::vector<kit::GridIdentity> identities;
};

}  // namespace br::application
