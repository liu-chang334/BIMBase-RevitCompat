/**
 * @file FrameEditPlan.h
 * @brief 框架替换与支撑批处理共享的工程快照、计算结果和确认状态。
 */
#pragma once
#include "kit/MemberStore.h"

namespace br::application {

/**
 * @brief 保存框架重建或支撑批处理的预览数据，对话框打开期间仅保留值和业务键。
 *
 * original 保留首次读取的工程状态。支撑预览按需建立轴线和业务键索引，
 * 提交时重新读取工程并比对快照，避免对已变化的构件执行旧方案。
 */
struct FrameEditPlan {
    kit::MemberInventory original;
    std::vector<model::MemberAxis> axes;  ///< 已匹配楼层的直线构件，包含占用跨位的桁架支撑。
    std::vector<BPDataKey> independentBraceKeys, interiorBraceKeys;  ///< 独立支撑全集和其中可确认位于内部的子集。
    std::vector<model::MemberAxis> braceAdditions;  ///< 补齐方案待写入的支撑轴线，单位为毫米。
    BR_BraceOptions options{};
    BR_BracePreview preview{};
    bool braceIndexReady = false;  ///< 已从快照生成支撑预览所需的索引。

    // 替换框架与支撑批处理互斥。未确认的预览不产生写入。
    enum class Action { None, ReplaceFrame, ApplyBraceBatch };
    Action action = Action::None;

    void indexBraceCandidates();
    void applyBraceBatch(BPProjectR project, const std::vector<PBStoreyPtr> &storeys) const;
};

}  // namespace br::application
