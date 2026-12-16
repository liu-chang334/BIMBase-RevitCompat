/**
 * @file StructuralTransaction.h
 * @brief 管理单次建模事务的工程绑定、目录、暂存构件及框架操作。
 */
#pragma once
#include "kit/MemberStore.h"
#include "kit/DatumStore.h"
#include "model/GridDraft.h"

namespace br::application {

/// @brief 会话的写入状态。只有 Started 状态可暂存并提交改动。
enum class TransactionState {
    Started,  ///< 事务已开始。
    Committed,  ///< 事务已提交。
    RolledBack,  ///< 事务已回滚。
    RecoveryRequired  ///< 无法确认回滚，需要检查工程。
};

struct FrameEditPlan;
struct GridPlan;

/**
 * @brief 管理一次建模命令的目录快照、暂存构件和批量操作。
 *
 * 目录由本会话的构件共享。调用方传入类型 ID 和标高 ID，
 * 构件内部保存目录下标。提交时重新核对工程并在一个撤销组中写入。
 */
class StructuralTransaction {
public:
    /**
     * @brief 绑定活动工程，按结构楼层生成标高目录，并为已有截面建立共享类型目录。
     * @param[in] project 会话绑定的可编辑工程。
     * @param[in] description 提交时用于撤销组的事务名称。
     * @param[in] abiVersion 会话协商的版本，v4 起读入统一标高，v5 起支持轴线，v6 起支持点式族实例。
     * @throws std::runtime_error 楼层标高、层高或截面目录无法通过校验。
     */
    StructuralTransaction(BPProjectR project, const char *description, int32_t abiVersion);

    /// @brief 释放会话目录、构件草稿和预览快照，未提交的操作随会话丢弃。
    ~StructuralTransaction();

    BR_Session token() const noexcept { return token_; }
    const std::vector<model::LevelRecord> &levels() const noexcept { return levels_; }
    const std::vector<model::DatumLevel> &datums() const noexcept { return datums_; }
    size_t initialLevelCount() const noexcept { return levels_.size() + originalDatums_.size(); }
    const std::deque<kit::FamilySymbolRecord> &familySymbols() const noexcept { return familySymbols_; }

    /// @brief 写入前确认事务状态、历史失败和活动工程。只读查询无须进入写入状态。
    void requireWritable() const;
    void recordWriteFailure(const char *message) noexcept;
    void requireRecovery() noexcept { state_ = TransactionState::RecoveryRequired; }
    void rollBack();

    /**
     * @brief 按保存的工程句柄重新查找工程，防止切换工程后误写。
     * @return 会话绑定且仍处于活动状态的工程引用。
     * @throws std::runtime_error 原工程已关闭或不再是活动工程。
     */
    BPProjectR requireActiveProject() const;

    /**
     * @brief 暂存一个统一标高，不改动结构楼层及已暂存构件的目录下标。
     * @param[in] elevation 工程绝对高程，单位为英尺。
     * @return 新标高记录，引用有效至下一次暂存标高或事务结束。
     * @throws std::runtime_error 标高重复、高程无效，或当前会话不允许创建标高。
     */
    const model::DatumLevel &createLevel(double elevation);

    /**
     * @brief 暂存一条直线或弧形轴线，首次使用时采集工程已有轴号。
     * @param[in] curve 有界水平基线，工程绝对坐标，单位为英尺。
     * @return 当前会话内的轴线 ID。
     * @throws std::runtime_error 几何、工程、会话版本或写入模式不满足要求。
     */
    BR_Id createGrid(const BR_Curve &curve);

    /// @brief 修改本次新建轴线的主轴号，同时更新占用的名称，禁止与其他轴号重复。
    void setGridName(BR_Id id, const std::wstring &name);

    /// @brief 按会话 ID 读取草稿或重新加载已提交的轴线，引用仅保证到下一次调用前有效。
    const model::GridDraft &grid(BR_Id id);

    /**
     * @brief 按点放置竖直结构柱，沿用原柱接口的目录、实例 ID 和约束写入流程。
     * @param[in] location 工程平面点，单位为英尺。新入口还允许 z 与参考标高重合。
     * @param[in] familySymbolId 当前会话中的柱类型 ID。
     * @param[in] levelId 参考标高 ID，统一标高须匹配唯一结构边界。
     * @param[in] structuralType 仅接受 BR_COLUMN。
     * @param[in] placement 新入口按层底推导层顶，br_new_column 保留显式约束。
     * @return 暂存柱的临时实例 ID。
     * @throws std::runtime_error 版本、选型、标高、坐标或结构用途无效。
     */
    BR_Id createFamilyInstance(BR_Point location, BR_Id familySymbolId, BR_Id levelId, int structuralType,
                               model::MemberLevelMode placement = model::MemberLevelMode::ReferenceLevel);

    /**
     * @brief 以绝对坐标暂存梁或支撑，保留轴线方向和圆弧几何。
     * @param[in] curve 有界轴线，单位为英尺。
     * @param[in] familySymbolId 当前会话中的框架类型 ID。
     * @param[in] levelId 放置标高 ID。
     * @param[in] structuralType BR_BEAM 或 BR_BRACE。
     * @param[in] placement 标高与结构楼层的映射方式。
     * @return 新构件的临时实例 ID。
     * @throws std::runtime_error 已暂存支撑批次，或目录引用、轴线、结构类型无效。
     */
    BR_Id createFamilyInstance(const BR_Curve &curve, BR_Id familySymbolId, BR_Id levelId, int structuralType,
                               model::MemberLevelMode placement = model::MemberLevelMode::ReferenceLevel);

    /**
     * @brief 修改柱的底、顶标高下标或支撑的参考标高下标，保留支撑的绝对坐标。
     * @param[in] instance 暂存构件的临时 ID。
     * @param[in] parameter 柱用 BR_BASE_LEVEL 或 BR_TOP_LEVEL，支撑用 BR_REFERENCE_LEVEL。
     * @param[in] levelId 目标标高 ID。
     * @throws std::runtime_error 实例 ID 或标高 ID 不属于本会话。
     * @throws std::invalid_argument 参数与构件类型不匹配。
     */
    void setLevel(BR_Id instance, int64_t parameter, BR_Id levelId);

    /**
     * @brief 将柱端相对标高的偏移由英尺换算为毫米，供提交时计算柱端高程。
     * @param[in] instance 暂存柱的临时 ID。
     * @param[in] parameter BR_BASE_OFFSET 或 BR_TOP_OFFSET。
     * @param[in] feet 柱端竖向偏移量，单位为英尺。
     * @throws std::runtime_error 目标不是本会话中的柱或偏移量无效。
     * @throws std::invalid_argument 参数编号不属于柱端偏移。
     */
    void setOffset(BR_Id instance, int64_t parameter, double feet);

    /**
     * @brief 按类别和尺寸复用或追加临时矩形类型，实际截面延迟到提交时解析。
     * @param[in] category BR_COLUMNS 或 BR_FRAMING。
     * @param[in] widthMm 矩形截面宽度，正整数毫米。
     * @param[in] heightMm 矩形截面高度，正整数毫米。
     * @return 共享目录中的类型引用，有效期至会话销毁。
     * @throws std::runtime_error 类别不受支持或尺寸非正。
     */
    const kit::FamilySymbolRecord &getOrAddRectangularSymbol(int category, int widthMm, int heightMm);

    /**
     * @brief 记录构件的材料选择，由提交阶段写入并校验材料关系。
     * @param[in] instance 暂存构件的临时 ID。
     * @param[in] material BR_FOLLOW_STOREY 或支持的材料等级枚举值。
     * @throws std::runtime_error 实例 ID 或材料选项无效。
     */
    void setMaterial(BR_Id instance, int material);

    /**
     * @brief 从原始快照中统计重建时可替换的构件。
     * @return 带有效框架标记的构件数量，排除桁架所属支撑。
     */
    int generatedFrameCount();

    /**
     * @brief 按调用方确认的数量启用框架替换，原构件保留至提交。
     * @param[in] expected 先前通过 generatedFrameCount() 核对的数量。
     * @throws std::runtime_error 无快照、数量不符、已准备替换或已有其他写入任务。
     */
    void prepareFrameReplacement(int expected);

    /**
     * @brief 根据工程快照计算独立支撑的批量操作范围，缓存方案供确认。
     * @param[in] options 操作类型、材料、截面选项及新增支撑的两端偏移（英尺）。
     * @return 本次预览的 ID、影响数量和预计剩余数量，工程保持不变。
     * @throws std::runtime_error 当前事务已暂存其他操作、参数无效或快照不可用。
     * @throws std::invalid_argument 偏移后高差无效或新增数量超过单批上限。
     */
    BR_BracePreview previewBraces(const BR_BraceOptions &options);

    /**
     * @brief 锁定已确认的支撑方案，实际增删改由 commit() 执行。
     * @param[in] previewId 当前会话最近一次非空预览的 ID。
     * @throws std::runtime_error 预览无效、与其他写入冲突或修改操作未指定任何变更。
     */
    void stageBraces(BR_Id previewId);

    /**
     * @brief 复核工程快照，在同一撤销组中写入统一标高、构件和轴线或执行支撑批次。
     * @note 普通空事务可直接结束。框架替换必须提供新构件。写入失败时尝试恢复原撤销位置。
     * @throws RollbackUnconfirmed 写入失败且无法确认工程已恢复。
     * @throws std::runtime_error 数据校验失败或构件写入结果不符合要求。
     */
    void commit();

    /**
     * @brief 确认提交后的构件仍然存在且 GUID 匹配，再导出其业务键。
     * @param[in] id 创建构件时返回的临时实例 ID。
     * @return 已保存构件的类 ID 和数据 ID。
     * @throws std::runtime_error 尚未提交、实例未知或构件已被删除、撤销或替换。
     */
    BR_Key instanceKey(BR_Id id) const;

private:
    struct StagedMember {
        model::MemberDraft draft;
        kit::MemberIdentity identity;  ///< 提交成功后才可通过 instanceKey 查询。
    };

    const BR_Session token_;
    BPProjectHandle projectHandle_;
    std::string name_;
    TransactionState state_ = TransactionState::Started;
    char failure_[1024] = {};  ///< 首次写入失败的诊断。
    std::vector<model::LevelRecord> levels_;
    const int32_t abiVersion_;
    kit::DatumSnapshot originalDatums_;  ///< 按工程业务键复查统一标高。
    std::vector<model::DatumLevel> datums_;  ///< 按会话 ID 递增，原始快照之后的条目为待创建标高。
    bool usesDatum_ = false;  ///< 构件引用已有统一标高时，提交也须复核其身份和高程。
    std::deque<kit::FamilySymbolRecord> familySymbols_;  ///< 追加临时类型不会使已借出的字符串指针失效。
    std::map<BR_Id, StagedMember> members_;  ///< 临时 ID 递增，按创建顺序写入。
    std::unique_ptr<FrameEditPlan> frame_;
    std::unique_ptr<GridPlan> grids_;  ///< 首次创建轴线时才查询工程轴线表。

    /// @brief 将轴线 ID 解析为当前批次的下标，防止误用目录或其他构件的 ID。
    size_t gridIndex(BR_Id id) const;

    /// @brief 原始目录长度固定，尾部新增项只在提交时写入。
    bool hasPendingLevels() const noexcept { return datums_.size() > originalDatums_.size(); }

    /// @brief 将结构边界 ID 或等高统一标高 ID 解析为原结构目录下标。
    size_t placementLevelIndex(BR_Id id);

    /// @brief 核对类型目录和写入模式，登记已完成几何校验的构件。
    BR_Id stageMember(model::MemberDraft member, BR_Id familySymbolId);

    /**
     * @brief 首次调用时采集构件清单，后续预览和重建共用该清单。
     * @return 当前事务持有的框架状态引用。
     * @throws std::runtime_error 事务已结束、曾写入失败、工程已切换或无法采集清单。
     */
    FrameEditPlan &framePlan();

    /**
     * @brief 查找待设置参数的暂存构件。
     * @param[in] id 创建构件时返回的临时实例 ID。
     * @return 当前事务持有的可修改构件记录。
     * @throws std::runtime_error 本会话中没有该临时实例。
     */
    model::MemberDraft &findMember(BR_Id id);
};

}  // namespace br::application
