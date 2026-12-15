/**
 * @file GridDraft.cpp
 * @brief 轴线单位转换、直线约束和轴号校验。
 */
#include "model/GridDraft.h"
#include "core/Validation.h"
#include <cmath>

namespace br::model {

BR_Curve GridDraft::curveInFeet() const {
    auto feet = [](BR_Point p) {
        return BR_Point{p.x / kMillimetresPerFoot, p.y / kMillimetresPerFoot, p.z / kMillimetresPerFoot};
    };
    return {curveMm.kind, feet(curveMm.start), feet(curveMm.end), curveMm.kind == BR_ARC ? feet(curveMm.point_on_arc) : BR_Point{}};
}

BR_Curve gridCurveInMillimetres(const BR_Curve &curve) {
    require(curve.kind == BR_LINE || curve.kind == BR_ARC, "Expected a straight or circular grid.");
    BR_Curve result{curve.kind, toMillimetres(curve.start), toMillimetres(curve.end), {}};
    if (curve.kind == BR_ARC) {
        result.point_on_arc = toMillimetres(curve.point_on_arc);
    } else {
        require(std::abs(result.end.z - result.start.z) <= kGeometryToleranceMm, "Grid line must be horizontal.");
        const double length = std::hypot(result.end.x - result.start.x, result.end.y - result.start.y);
        require(std::isfinite(length) && length > kGeometryToleranceMm, "Invalid or degenerate grid line.");
        result.end.z = result.start.z;
    }
    return result;
}

void validateGridName(const std::wstring &name) {
    // 与托管 IsNullOrWhiteSpace 的 Unicode 分隔符一致，不依赖宿主线程的 C 语言区域设置。
    // 其余空白（制表符、换行等）均在下方作为控制字符拒绝。
    constexpr auto kSeparators = L" \u00a0\u1680\u2000\u2001\u2002\u2003\u2004\u2005\u2006\u2007\u2008\u2009"
                                 L"\u200a\u2028\u2029\u202f\u205f\u3000";
    require(name.find_first_not_of(kSeparators) != std::wstring::npos, "Grid name cannot be empty or whitespace.");
    for (size_t i = 0; i < name.size(); ++i) {
        const auto c = name[i];
        require(c >= 0x20 && (c < 0x7f || c > 0x9f), "Grid name contains a control character.");
        if (c >= 0xd800 && c <= 0xdfff) {
            require(c < 0xdc00 && i + 1 < name.size() && name[i + 1] >= 0xdc00 && name[i + 1] <= 0xdfff,
                    "Invalid UTF-16 grid name.");
            ++i;
        }
    }
}

std::wstring nextGridName(const std::wstring &previous, const std::set<std::wstring> &occupied) {
    // 对数字后缀逐位进位，保留前缀和前导零，无需将可能很长的轴号转换为整数。
    auto candidate = previous;
    size_t first = candidate.size();
    while (first && candidate[first - 1] >= L'0' && candidate[first - 1] <= L'9')
        --first;
    wchar_t low = L'0', high = L'9';
    if (first == candidate.size()) {
        first = 0;
        if (!candidate.empty() && candidate.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ") == std::wstring::npos) {
            low = L'A';
            high = L'Z';
        } else if (!candidate.empty() && candidate.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz") == std::wstring::npos) {
            low = L'a';
            high = L'z';
        } else {
            candidate.clear();
        }
    }
    do {
        size_t pos = candidate.size();
        while (pos > first && candidate[pos - 1] == high)
            candidate[--pos] = low;
        if (pos > first)
            ++candidate[pos - 1];
        else
            candidate.insert(first, 1, low == L'0' ? L'1' : low);
    } while (occupied.count(candidate));
    return candidate;
}

}  // namespace br::model
