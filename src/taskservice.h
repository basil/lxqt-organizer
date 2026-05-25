#ifndef TASKSERVICE_H
#define TASKSERVICE_H

#include "calendarsnapshot.h"
#include "collectionservice.h"
#include "itemidentity.h"
#include "storageoperationresult.h"
#include "vdiritemrepository.h"

#include <QList>
#include <QFuture>
#include <QSet>
#include <QString>

#include <memory>

class VdirIoScheduler;

// @thread any-thread; caches live behind store mutexes and writes use VdirIoScheduler.
class TaskService
{
public:
    using TaskSaveResult = StorageResult<TaskSnapshot>;
    using TaskMoveResult = StorageMoveResult<TaskSnapshot>;

    explicit TaskService(const CollectionService &collections, const VdirIoScheduler &vdirIo);
    ~TaskService();

    QList<TaskSnapshot> taskSnapshots(QList<ReadFailure> *readFailures = nullptr) const;
    TaskSaveResult addTask(const TaskSnapshot &task, const QString &collectionId = QString()) const;
    TaskSaveResult updateTask(const TaskSnapshot &task) const;
    TaskMoveResult moveTask(const TaskSnapshot &task, const QString &destinationCollectionId) const;
    StorageStatus deleteTask(const TaskSnapshot &task) const;
    StorageStatus deleteTask(const StorageRef &storage, const QString &uid) const;
    // Async methods submit storage work directly to VdirIoScheduler.
    QFuture<TaskSaveResult> addTaskAsync(const TaskSnapshot &task, const QString &collectionId = QString()) const;
    QFuture<TaskSaveResult> updateTaskAsync(const TaskSnapshot &task) const;
    QFuture<TaskMoveResult> moveTaskAsync(const TaskSnapshot &task, const QString &destinationCollectionId) const;
    QFuture<StorageStatus> deleteTaskAsync(const TaskSnapshot &task) const;
    QFuture<StorageStatus> deleteTaskAsync(const StorageRef &storage, const QString &uid) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;
    void retainRepositoriesForCollections(const QList<Collection> &collections) const;
    static bool rollForwardTaskTo(TaskSnapshot *task, const QDate &today);

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // TASKSERVICE_H
