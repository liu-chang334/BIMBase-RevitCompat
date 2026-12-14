#pragma once
#include "../Structure.h"
#include "BraceLayout.h"

namespace br {
using Profile = PBBimCoreModel::PBStandardSectionProfile;
using ProfilePtr = PBBimCoreModel::PBStandardSectionProfilePtr;
constexpr double tolerance = 0.01;  // mm

BR_Id nextId();
std::vector<PBStoreyPtr> activeStoreys();
std::deque<Symbol> projectSymbols(BPProjectR project);
ProfilePtr resolveSection(BPProjectR project, const Symbol &symbol);
ProfilePtr rectangularProfile(int widthMm, int heightMm);

struct ExistingMember {
    std::string guid;
    Axis axis;
    bool arc, independent, marked;

    bool operator==(const ExistingMember &other) const {
        return guid == other.guid && axis == other.axis && arc == other.arc &&
               independent == other.independent && marked == other.marked;
    }
};
using Inventory = std::map<BPDataKey, ExistingMember>;

// Only values and business keys survive the dialog. Never keep a live KIT member here.
struct FrameState {
    Inventory original;
    std::vector<Axis> axes;
    std::vector<BPDataKey> independent, interior;
    std::vector<Axis> additions;
    BR_BraceOptions options{};
    BR_BracePreview preview{};
    bool indexed = false;
    bool prepared = false;
    bool staged = false;
};

Inventory readInventory(BPProjectR project, const std::vector<Level> &levels);
void removeMembers(BPProjectR project, const Inventory &all, const std::vector<BPDataKey> &keys, bool rebuild);
void removePrevious(BPProjectR project, const Inventory &inventory);
void applyBraces(BPProjectR project, const FrameState &state, const std::vector<PBStoreyPtr> &floors);
void insertMember(BPProjectR project, PBStorey &floor, const ProfilePtr &profile, Member &member, bool mark);
void editBrace(BPProjectR project, BPDataKeyCR key, const ProfilePtr &profile, int material);
bool isFrameMember(const PBObject &object);
bool independentBrace(PBBim::PBBimStruct::PBStructBrace &brace);
}  // namespace br
