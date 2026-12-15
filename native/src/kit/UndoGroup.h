/**
 * @file UndoGroup.h
 * @brief 封装 KIT 撤销组，写入异常时恢复原事务位置。
 */
#pragma once
#include "kit/ProjectCatalog.h"
#include "core/Validation.h"

namespace br::kit {

/// @brief 在原工程写入并合并撤销。事务通知后的回读失败也恢复撤销位置并核对业务数据。
template <class Write, class VerifyWrite, class VerifyRollback>
void runInUndoGroup(BPProjectR project, const std::string &name, Write write, VerifyWrite verifyWrite, VerifyRollback verifyRollback) {
    const auto handle = project.getProjectHandle();
    auto *manager = BPApplication::getInstance().getTransactionManager();
    require(manager && manager->isActive() && manager->isTransactionEnable(project), "Project undo is disabled.");
    require(manager->getTxnGroupCount() == 0, "Cannot start a nested KIT transaction group.");
    manager->finishTransaction();
    requireActiveProject(handle);
    const auto saved = manager->getCurrTransactionPos();
    require(saved.m_pos >= 0, "Cannot save the undo position.");

    bool open = false;
    auto finish = [&] {
        requireActiveProject(handle);
        if (open) {
            manager->endTransactionGroup();
            open = false;
            requireActiveProject(handle);
        }
        manager->finishTransaction();
    };
    // MFC 以指针抛出异常。恢复路径不向外传递二次异常，须在本地释放。
    auto attempt = [](auto operation) noexcept {
        try {
            operation();
            return true;
        } catch (CException *error) {
            if (error)
                error->Delete();
        } catch (...) {
        }
        return false;
    };
    auto recover = [&] {
        const bool flushed = attempt(finish);
        bool reverted = false;
        const bool verified = attempt([&] {
            // 撤销位置只含整数下标，切换工程后不可用旧下标撤销新工程。
            requireActiveProject(handle);
            // KIT can report ERROR for an empty group with an unchanged undo position.
            const auto status = manager->cancelToPos(saved, false);
            reverted = (status == P3DStatus::SUCCESS || flushed) && manager->getCurrTransactionPos().m_pos == saved.m_pos &&
                       manager->getTxnGroupCount() == 0;
            verifyRollback();
        });
        if (!reverted || !verified)
            throw RollbackUnconfirmed{};
    };
    try {
        manager->startTransactionGroup(true);
        open = true;
        requireActiveProject(handle);
        manager->setTransactionDescription(name.c_str());
        write();
        finish();
        requireActiveProject(handle);
        verifyWrite();
        requireActiveProject(handle);
    } catch (CException *error) {
        if (error)
            error->Delete();
        recover();
        throw std::runtime_error("MFC exception in BIMBase KIT.");
    } catch (...) {
        recover();
        throw;
    }
}

}  // namespace br::kit
