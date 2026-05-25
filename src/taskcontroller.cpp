#include "taskcontroller.h"

TaskController::TaskController(const CollectionService &collections, const TaskService &tasks)
    : m_collections(collections)
    , m_tasks(tasks)
{}

const CollectionService &TaskController::collections() const
{
    return m_collections;
}

const TaskService &TaskController::tasks() const
{
    return m_tasks;
}

QList<TaskSnapshot> TaskController::taskSnapshots(QList<ReadFailure> *readFailures) const
{
    return m_tasks.taskSnapshots(readFailures);
}

QFuture<TaskService::TaskSaveResult> TaskController::addTaskAsync(const TaskSnapshot &task,
                                                                  const QString &collectionId) const
{
    return m_tasks.addTaskAsync(task, collectionId);
}

QFuture<TaskService::TaskSaveResult> TaskController::updateTaskAsync(const TaskSnapshot &task) const
{
    return m_tasks.updateTaskAsync(task);
}

QFuture<TaskService::TaskMoveResult> TaskController::moveTaskAsync(const TaskSnapshot &task,
                                                                   const QString &destinationCollectionId) const
{
    return m_tasks.moveTaskAsync(task, destinationCollectionId);
}

QFuture<StorageStatus> TaskController::deleteTaskAsync(const TaskSnapshot &task) const
{
    return m_tasks.deleteTaskAsync(task);
}

bool TaskController::rollForwardTaskTo(TaskSnapshot *task, const QDate &today)
{
    return TaskService::rollForwardTaskTo(task, today);
}
