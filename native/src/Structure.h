// Structure.h: 结构建模数据和事务管理类
#pragma once

#include "bimbase_revit.h"
#include "Kit.h"

namespace br {

/// @brief 条件检查函数
inline void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

/// @brief 业务键转换函数
inline BR_Key businessKey(BPDataKeyCR key) { return {key.getClassId(), key.getDataId().getValue()}; }

/// @brief 回滚异常类型
struct RollbackUnconfirmed {};

/// @brief 标高结构体
struct Level {
    BR_Id id;
    double elevation;  // mm
    std::string storeyGuid;
    int floorNumber;
    double height;  // 0 表示独立层顶，不可作为构件底标高
    size_t floorIndex;
};

/// @brief 族类型结构体
struct Symbol {
    BR_Id id, family;
    int category;
    BPDataKey section;
    std::string guid;
    std::wstring familyName, name;
    double width, height;
};

/// @brief 构件结构体
struct Member {
    int kind;
    size_t symbol, base, top;
    BR_Point start, end;
    double baseOffset = 0, topOffset = 0;
    BPDataKey key;
    std::string guid;
    int material = BR_FOLLOW_STOREY;
};

/// @brief 事务状态枚举
enum class State {
    Started,  // 事务已开始
    Committed,  // 事务已提交
    RolledBack,  // 事务已回滚
    RecoveryRequired  // 无法确认回滚,需要检查工程
};

struct FrameState;

/// @brief 事务管理类
class Transaction {
public:
    Transaction(BPProjectR project, const char *description);
    ~Transaction();

    const BR_Session token;
    State state = State::Started;
    char failure[1024] = {};
    std::vector<Level> levels;
    std::deque<Symbol> symbols;  // 追加临时矩形类型时，已返回的字符串地址保持有效
    std::map<BR_Id, Member> members;  // Increasing IDs preserve the plugin's creation order.

    BPProjectR activeProject() const;
    BR_Id add(int kind, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level);
    void setLevel(BR_Id instance, int64_t parameter, BR_Id level);
    void setOffset(BR_Id instance, int64_t parameter, double feet);
    const Symbol &rectangle(int category, int widthMm, int heightMm);
    void setMaterial(BR_Id instance, int material);
    int frameCount();
    void prepareFrame(int expected);
    BR_BracePreview previewBraces(const BR_BraceOptions &options);
    void stageBraces(BR_Id previewId);
    void commit(BPProjectR project);
    BR_Key instanceKey(BR_Id id) const;

    static constexpr double mmPerFoot = 304.8;

private:
    BPProjectHandle projectHandle;
    std::string name;
    std::unique_ptr<FrameState> frame;
    FrameState &snapshot();
    Member &findMember(BR_Id id);
};

}  // namespace br
