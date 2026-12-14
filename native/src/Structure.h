#pragma once

#include "bimbase_revit.h"
#include "Kit.h"

namespace br {

inline void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

inline BR_Key businessKey(BPDataKeyCR key) {
    return {key.getClassId(), key.getDataId().getValue()};
}

struct RollbackUnconfirmed {};

struct Level {
    BR_Id id;
    double elevation;  // mm. The final level is the roof of the last storey.
    std::string storeyGuid;
    int floorNumber;
};

struct Symbol {
    BR_Id id, family;
    int category;
    BPDataKey section;
    std::string guid;
    std::wstring familyName, name;
    double width, height;
};

struct Member {
    int kind;
    size_t symbol, base, top;
    BR_Point start, end;
    double baseOffset = 0, topOffset = 0;
    BPDataKey key;
    std::string guid;
};

enum class State { Started, Committed, RolledBack, RecoveryRequired };

class Transaction {
public:
    Transaction(BPProjectR project, const char* description);

    const BR_Session token;
    State state = State::Started;
    char failure[1024] = {};
    std::vector<Level> levels;
    std::vector<Symbol> symbols;
    std::map<BR_Id, Member> members;  // Increasing IDs preserve the plugin's creation order.

    BPProjectR activeProject() const;
    BR_Id add(int kind, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level);
    void setLevel(BR_Id instance, int64_t parameter, BR_Id level);
    void setOffset(BR_Id instance, int64_t parameter, double feet);
    void commit(BPProjectR project);
    BR_Key instanceKey(BR_Id id) const;

    static constexpr double mmPerFoot = 304.8;

private:
    BPProjectHandle projectHandle;
    std::string name;
    Member& findMember(BR_Id id);
};

}  // namespace br
