/**
 * @file MemberDraft.h
 * @brief 结构楼层与构件草稿，内部长度均为毫米。
 */
#pragma once
#include "bimbase_revit.h"
#include <optional>
#include <string>
#include <vector>

namespace br::model {

inline constexpr double kMillimetresPerFoot = 304.8;
inline constexpr double kGeometryToleranceMm = 0.01;  ///< 校验标高、截面尺寸和轴线长度使用的毫米容差。

double toMillimetres(double feet);
BR_Point toMillimetres(BR_Point point);

/// @brief 事务中的标高记录，结构楼层按相邻的底、顶标高定位。
struct LevelRecord {
    BR_Id id;
    double elevationMm;  ///< 绝对高程，单位为毫米。
    std::string storeyGuid;
    int storeyNumber;
    double heightMm;  ///< 层高（毫米），为 0 表示独立层顶，不可作为构件底标高。
    size_t storeyIndex;  ///< 对应工程结构楼层的下标，独立层顶为 SIZE_MAX。
};

/// @brief 族实例按参考标高推导楼层，原柱和端点接口保留显式设置约束的约定。
enum class MemberLevelMode { ReferenceLevel, ExplicitConstraints };

/// @brief 单个暂存构件，通过目录下标共享类型和标高。
struct MemberDraft {
    int kind;
    size_t familySymbolIndex, baseLevelIndex, topLevelIndex;  ///< 依次为类型、底标高、顶标高的目录下标。
    BR_Point start, end;  ///< 内部端点坐标使用毫米，柱的高程在提交时计算。
    std::optional<BR_Point> arcMidpoint;  ///< 圆弧梁的半程点（毫米），由三点确定的有向弧计算。
    double baseOffsetMm = 0, topOffsetMm = 0;
    int material = BR_FOLLOW_STOREY;

    /**
     * @brief 检查柱插入点的高程，按真实楼层边界初始化约束。偏移留到提交时计算。
     * @param[in] levels 按高程排列的结构边界目录，不含独立统一标高。
     * @param[in] index 参考标高在结构边界目录中的下标。
     * @param[in] mode 是否从参考标高向上推导柱顶。
     * @throws std::runtime_error 点高程与放置方式不符，或层底缺少相邻的层顶。
     */
    void assignColumnLevels(const std::vector<LevelRecord> &levels, size_t index, MemberLevelMode mode);

    /// @brief 根据参考标高、轴线和调用方式选择相邻楼层。
    void assignFramingLevels(const std::vector<LevelRecord> &levels, size_t index, MemberLevelMode mode);

    /// @brief 校验相邻标高，按约束和偏移计算柱端高程，保持梁和支撑的绝对高程。
    void prepareForCommit(const std::vector<LevelRecord> &levels);
};

}  // namespace br::model
