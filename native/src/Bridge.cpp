#include "Structure.h"

#ifndef _M_X64
#error The BIMBase native bridge requires x64.
#endif
static_assert(sizeof(BR_Point) == 24 && sizeof(BR_Key) == 16);
static_assert(sizeof(BR_Level) == 32 && offsetof(BR_Level, floor_number) == 24);
static_assert(sizeof(BR_Symbol) == 72 && offsetof(BR_Symbol, family_name) == 32 && offsetof(BR_Symbol, width) == 56);
static_assert(sizeof(BR_BraceOptions) == 40 && offsetof(BR_BraceOptions, start_offset) == 24);
static_assert(sizeof(BR_BracePreview) == 16);

namespace {
using namespace br;

// Only the UI thread can enter the session. Never accept a native pointer from managed code.
std::unique_ptr<Transaction> current;
thread_local char diagnostic[1024];
thread_local bool inCall = false;

struct CallScope {
    CallScope() { inCall = true; }
    ~CallScope() { inCall = false; }
};

template <class Work> int32_t invokeBridge(Work work, BR_Session writing = 0) noexcept {
    diagnostic[0] = 0;
    Transaction *pending = nullptr;
    try {
        require(!inCall, "Reentrant BIMBase bridge call.");
        CallScope scope;
        require(::GetCurrentThreadId() == BIMBase::FrameWork::BPAsynchronousUtil::getMainThreadID(),
                "Run this command on the BIMBase UI thread.");
        if (writing) {
            require(current && current->token == writing, "Invalid or expired transaction.");
            if (current->state == State::RecoveryRequired)
                throw RollbackUnconfirmed{};
            require(current->state == State::Started, "Transaction has ended.");
            pending = current.get();
            require(!pending->failure[0], pending->failure);
            pending->activeProject();
        }
        work();
        return BR_OK;
    } catch (const RollbackUnconfirmed &) {
        strcpy_s(diagnostic, "KIT could not confirm rollback. Inspect the project before retrying.");
        if (pending)
            pending->state = State::RecoveryRequired;
        return BR_ROLLBACK_UNCONFIRMED;
    } catch (const std::exception &error) {
        strncpy_s(diagnostic, error.what(), _TRUNCATE);
    } catch (CException *error) {
        if (error)
            error->Delete();
        strcpy_s(diagnostic, "MFC exception in BIMBase KIT.");
    } catch (...) {
        strcpy_s(diagnostic, "Unknown exception in BIMBase KIT.");
    }
    // The sample catches AddInstance failures and may still call Commit.
    if (pending && !pending->failure[0])
        strcpy_s(pending->failure, diagnostic[0] ? diagnostic : "Structural write failed.");
    return BR_FAILED;
}

Transaction &session(BR_Session token) {
    require(current && current->token == token, "Invalid or expired transaction.");
    return *current;
}

template <class Work> int32_t edit(BR_Session token, Work work) noexcept {
    return invokeBridge([&] { work(session(token)); }, token);
}

BR_Symbol publicSymbol(const br::Symbol &s) {
    const auto key = s.section.isValid() ? businessKey(s.section) : BR_Key{};
    return {s.id, s.family, key, s.familyName.c_str(), s.name.c_str(), s.category,
            s.width / br::Transaction::mmPerFoot, s.height / br::Transaction::mmPerFoot};
}
}  // namespace

extern "C" {

const char *br_last_error() noexcept { return diagnostic; }

int32_t br_begin(int32_t abi, const char *name, BR_Session *handle, int32_t *levels, int32_t *symbols) noexcept {
    return invokeBridge([&] {
        require(abi == BR_ABI_VERSION, "Incompatible BIMBase.Revit.Native ABI.");
        require(name && *name && handle && levels && symbols, "Missing transaction name or output.");
        require(!current, "Close the previous transaction before starting another.");
        auto *manager = BPApplication::getInstance().getProjectManager();
        auto *project = manager ? manager->getActiveProject() : nullptr;
        require(project && !project->isReadOnly(), "Open an editable BIMBase project.");
        auto tx = std::make_unique<br::Transaction>(*project, name);
        require(tx->levels.size() <= INT32_MAX && tx->symbols.size() <= INT32_MAX, "Catalog exceeds the ABI size limit.");
        *levels = static_cast<int32_t>(tx->levels.size());
        *symbols = static_cast<int32_t>(tx->symbols.size());
        *handle = tx->token;
        current = std::move(tx);
    });
}

int32_t br_level(BR_Session token, int32_t index, BR_Level *level) noexcept {
    return invokeBridge([&] {
        auto &tx = session(token);
        tx.activeProject();
        require(level && index >= 0 && static_cast<size_t>(index) < tx.levels.size(), "Invalid level index or output.");
        const auto &entry = tx.levels[index];
        *level = {entry.id, entry.elevation / br::Transaction::mmPerFoot,
                  entry.height / br::Transaction::mmPerFoot, entry.floorNumber};
    });
}

int32_t br_symbol(BR_Session token, int32_t index, BR_Symbol *symbol) noexcept {
    return invokeBridge([&] {
        auto &tx = session(token);
        tx.activeProject();
        require(symbol && index >= 0 && static_cast<size_t>(index) < tx.symbols.size(), "Invalid symbol index or output.");
        *symbol = publicSymbol(tx.symbols[index]);
    });
}

int32_t br_rectangular_symbol(BR_Session token, int32_t category, int32_t width, int32_t height, BR_Symbol *output) noexcept {
    return edit(token, [&](br::Transaction &tx) {
        require(output, "Missing section output.");
        *output = publicSymbol(tx.rectangle(category, width, height));
    });
}

int32_t br_set_material(BR_Session token, BR_Id instance, int32_t material) noexcept {
    return edit(token, [&](br::Transaction &tx) { tx.setMaterial(instance, material); });
}

int32_t br_frame_count(BR_Session token, int32_t *count) noexcept {
    return invokeBridge([&] {
        require(count, "Missing frame count.");
        *count = session(token).frameCount();
    });
}

int32_t br_prepare_frame(BR_Session token, int32_t expected) noexcept {
    return edit(token, [&](br::Transaction &tx) { tx.prepareFrame(expected); });
}

int32_t br_preview_braces(BR_Session token, const BR_BraceOptions *options, BR_BracePreview *preview) noexcept {
    // A validation error in a preview must not poison the editable transaction.
    return invokeBridge([&] {
        require(options && preview, "Missing brace options or preview.");
        *preview = session(token).previewBraces(*options);
    });
}

int32_t br_stage_braces(BR_Session token, BR_Id id) noexcept {
    return edit(token, [&](br::Transaction &tx) { tx.stageBraces(id); });
}

int32_t br_new_column(BR_Session token, BR_Point point, BR_Id symbol, BR_Id level, BR_Id *instance) noexcept {
    return edit(token, [&](br::Transaction &tx) {
        require(instance, "Missing column ID output.");
        *instance = tx.add(BR_COLUMN, point, point, symbol, level);
    });
}

int32_t br_new_framing(BR_Session token, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level, int32_t kind,
                       BR_Id *instance) noexcept {
    return edit(token, [&](br::Transaction &tx) {
        require(instance && (kind == BR_BEAM || kind == BR_BRACE), "Expected a Beam or Brace and an ID output.");
        *instance = tx.add(kind, start, end, symbol, level);
    });
}

int32_t br_set_level(BR_Session token, BR_Id instance, int64_t parameter, BR_Id level) noexcept {
    return edit(token, [&](br::Transaction &tx) { tx.setLevel(instance, parameter, level); });
}

int32_t br_set_offset(BR_Session token, BR_Id instance, int64_t parameter, double feet) noexcept {
    return edit(token, [&](br::Transaction &tx) { tx.setOffset(instance, parameter, feet); });
}

int32_t br_commit(BR_Session token) noexcept {
    return edit(token, [](br::Transaction &tx) { tx.commit(tx.activeProject()); });
}

int32_t br_instance_key(BR_Session token, BR_Id instance, BR_Key *key) noexcept {
    return invokeBridge([&] {
        require(key, "Missing business key output.");
        *key = session(token).instanceKey(instance);
    });
}

int32_t br_rollback(BR_Session token) noexcept {
    return invokeBridge([&] {
        auto &tx = session(token);
        if (tx.state == br::State::RecoveryRequired)
            throw br::RollbackUnconfirmed{};
        require(tx.state == br::State::Started, "Transaction has ended.");
        tx.members.clear();
        tx.state = br::State::RolledBack;
    });
}

int32_t br_close(BR_Session token) noexcept {
    return invokeBridge([&] {
        session(token);
        current.reset();
    });
}

}  // extern "C"
