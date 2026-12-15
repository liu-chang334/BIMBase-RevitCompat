/**
 * @file UndoGroup.h
 * @brief 封装 KIT 撤销组，写入异常时恢复原事务位置。
 */
#pragma once
#include "kit/BimBaseSdk.h"
#include "core/Validation.h"

namespace br::kit {

template <class Write> void runInUndoGroup(BPProjectR project, const std::string &name, Write write) {
    auto *manager = BPApplication::getInstance().getTransactionManager();
    require(manager && manager->isActive() && manager->isTransactionEnable(project), "Project undo is disabled.");
    require(manager->getTxnGroupCount() == 0, "Cannot start a nested KIT transaction group.");
    manager->finishTransaction();
    const auto saved = manager->getCurrTransactionPos();
    require(saved.m_pos >= 0, "Cannot save the undo position.");

    bool open = false;
    auto finish = [&] {
        if (open) {
            manager->endTransactionGroup();
            open = false;
        }
        manager->finishTransaction();
    };
    try {
        manager->startTransactionGroup(true);
        open = true;
        manager->setTransactionDescription(name.c_str());
        write();
        finish();
    } catch (...) {
        // Even a listener that throws during finalization must not prevent cancellation.
        bool flushed = false;
        try {
            finish();
            flushed = true;
        } catch (...) {
        }
        bool reverted = false;
        try {
            // KIT can report ERROR for an empty group with an unchanged undo position.
            const auto status = manager->cancelToPos(saved, false);
            reverted = (status == P3DStatus::SUCCESS || flushed) && manager->getCurrTransactionPos().m_pos == saved.m_pos &&
                       manager->getTxnGroupCount() == 0;
        } catch (...) {
        }
        if (!reverted)
            throw RollbackUnconfirmed{};
        throw;
    }
}

}  // namespace br::kit
