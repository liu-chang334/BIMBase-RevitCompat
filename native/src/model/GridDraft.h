/**
 * @file GridDraft.h
 * @brief 独立轴线的几何、主轴号及命名规则，不持有工程对象。
 */
#pragma once
#include "model/MemberDraft.h"
#include <set>

namespace br::model {

/// @brief 单根轴线的草稿或回读值。圆弧在暂存时规范为两端和弧长中点。
struct GridDraft {
    BR_Curve curveMm;  ///< 工程绝对坐标（毫米），不叠加楼层高程。
    std::wstring name;  ///< 主轴号，使用 UTF-16。

    /// @brief 将当前基线复制为外部接口的英尺坐标，直线的弧上点清零。
    BR_Curve curveInFeet() const;
};

/// @brief 转换轴线输入并检查直线。圆弧保留原弧上点，交由共用拟圆函数检查和规范化。
BR_Curve gridCurveInMillimetres(const BR_Curve &curve);

/// @brief 检查主轴号的 UTF-16 编码，拒绝空白名称和控制字符。
void validateGridName(const std::wstring &name);

/**
 * @brief 延续本批最后一根轴线的数字或字母序列，跳过已占用的轴号。
 * @param[in] previous 本批上一根轴线的当前主轴号，首根传空串。
 * @param[in] occupied 工程已有和本次暂存的轴号。
 * @return 可用于新轴线的名称。没有可延续序列时从 1 开始。
 */
std::wstring nextGridName(const std::wstring &previous, const std::set<std::wstring> &occupied);

}  // namespace br::model
