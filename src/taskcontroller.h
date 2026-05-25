#ifndef TASKCONTROLLER_H
#define TASKCONTROLLER_H

#include "collectionservice.h"
#include "taskservice.h"

class TaskController
{
public:
    TaskController(const CollectionService &collections, const TaskService &tasks);

    const CollectionService &collections() const;
    const TaskService &tasks() const;
    QList<TaskSnapshot> taskSnapshots(QList<ReadFailure> *readFailures = nullptr) const;
    // Async methods return worker-thread work; callers must use QFutureWatcher
    // or another queued UI-thread handoff before touching widgets.
    QFuture<TaskService::TaskSaveResult> addTaskAsync(const TaskSnapshot &task,
                                                      const QString &collectionId = QString()) const;
    QFuture<TaskService::TaskSaveResult> updateTaskAsync(const TaskSnapshot &task) const;
    QFuture<TaskService::TaskMoveResult> moveTaskAsync(const TaskSnapshot &task,
                                                       const QString &destinationCollectionId) const;
    QFuture<StorageStatus> deleteTaskAsync(const TaskSnapshot &task) const;
    static bool rollForwardTaskTo(TaskSnapshot *task, const QDate &today);

private:
    const CollectionService &m_collections;
    const TaskService &m_tasks;
};

#endif // TASKCONTROLLER_H
