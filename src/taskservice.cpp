#include "taskservice.h"

#include "calendaritemstore.h"
#include "calendarsnapshot_p.h"
#include "calendarobjectrepository.h"
#include "calendarobjectutils.h"
#include "vdirioscheduler.h"

#include <QDateTime>
#include <QDebug>
#include <QLoggingCategory>
#include <QPromise>
#include <QStringList>

#include <KCalendarCore/Todo>

#include <algorithm>
#include <utility>

namespace {

Q_LOGGING_CATEGORY(storageLog, "lxqt.organizer.storage")

using WritableCalendarItem = CalendarItemStore::WritableCalendarItem;

bool calendarHasIncidences(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    return !calendar.isNull() && (!calendar->events().isEmpty() || !calendar->rawTodos().isEmpty());
}

ReadFailure readFailureForCalendarItem(const QString &collectionId,
                                       const CalendarObjectRepository::ReadResult &readResult)
{
    StorageRef storage = readResult.object.storage;
    if (storage.collectionId.isEmpty())
    {
        storage.collectionId = collectionId;
    }
    return ReadFailure{storage, readResult.status};
}

VdirPath ioPathForCollection(const std::optional<Collection> &collection)
{
    if (!collection)
    {
        return VdirPath::fromCanonicalPath(QString());
    }
    return VdirPath::fromCanonicalPath(collection->canonicalPath.isEmpty() ? collection->path : collection->canonicalPath);
}

VdirPath firstIoPathInLockOrder(const QList<std::optional<Collection>> &collections)
{
    QStringList paths;
    for (const std::optional<Collection> &collection : collections)
    {
        const QString path = ioPathForCollection(collection).path();
        if (!path.isEmpty())
        {
            paths.append(path);
        }
    }
    std::sort(paths.begin(), paths.end());
    return VdirPath::fromCanonicalPath(paths.isEmpty() ? QString() : paths.constFirst());
}

template <typename Result> QFuture<Result> completedFuture(Result result)
{
    QPromise<Result> promise;
    QFuture<Result> future = promise.future();
    promise.start();
    promise.addResult(std::move(result));
    promise.finish();
    return future;
}

TaskService::TaskSaveResult taskSaveIoFailure()
{
    TaskService::TaskSaveResult result;
    result.status = StorageStatus::IoError;
    return result;
}

TaskService::TaskSaveResult taskSaveFailure(StorageStatus status, const TaskSnapshot &task)
{
    TaskService::TaskSaveResult result;
    result.status = status;
    result.snapshot = task;
    return result;
}

TaskService::TaskMoveResult taskMoveIoFailure()
{
    TaskService::TaskMoveResult result;
    result.move = MoveOutcome::preconditionFailed(StorageStatus::IoError, {}, {});
    return result;
}

TaskService::TaskMoveResult taskMoveFailure(StorageStatus status,
                                            const TaskSnapshot &task,
                                            const QString &destinationCollectionId)
{
    TaskService::TaskMoveResult result;
    result.snapshot = task;
    StorageRef destination;
    destination.collectionId = destinationCollectionId;
    result.move = MoveOutcome::preconditionFailed(status, task.storage, destination);
    return result;
}

KCalendarCore::Todo::Ptr todoForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return {};
    }

    KCalendarCore::Todo::Ptr matched;
    for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
    {
        if (todo.isNull() || todo->uid() != uid)
        {
            continue;
        }
        if (!matched.isNull())
        {
            return {};
        }
        matched = todo;
    }
    return matched;
}

void sortTaskSnapshots(QList<TaskSnapshot> *tasks)
{
    std::sort(tasks->begin(), tasks->end(), [](const TaskSnapshot &first, const TaskSnapshot &second) {
        const bool firstDone = !first.todo.isNull() && first.todo->isCompleted();
        const bool secondDone = !second.todo.isNull() && second.todo->isCompleted();
        if (firstDone != secondDone)
        {
            return !firstDone;
        }

        const QDateTime firstDue = !first.todo.isNull() && first.todo->hasDueDate() ? first.todo->dtDue() : QDateTime();
        const QDateTime secondDue =
            !second.todo.isNull() && second.todo->hasDueDate() ? second.todo->dtDue() : QDateTime();
        if (firstDue.isValid() != secondDue.isValid())
        {
            return firstDue.isValid();
        }
        if (firstDue.isValid() && firstDue != secondDue)
        {
            return firstDue < secondDue;
        }

        const QString firstSummary = first.todo.isNull() ? QString() : first.todo->summary().toCaseFolded();
        const QString secondSummary = second.todo.isNull() ? QString() : second.todo->summary().toCaseFolded();
        return firstSummary < secondSummary;
    });
}

} // namespace

class TaskService::Impl
{
public:
    explicit Impl(const CollectionService &collectionService, const VdirIoScheduler &scheduler)
        : collections(collectionService)
        , calendarItems(collectionService, scheduler)
        , vdirIo(scheduler)
    {}

    const CollectionService &collections;
    CalendarItemStore calendarItems;
    const VdirIoScheduler &vdirIo;
};

TaskService::TaskService(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_impl(std::make_unique<Impl>(collections, vdirIo))
{}

TaskService::~TaskService() = default;

void TaskService::clearCache() const
{
    m_impl->calendarItems.clearCache();
}

void TaskService::clearCacheForCollections(const QSet<QString> &collectionIds) const
{
    m_impl->calendarItems.clearCacheForCollections(collectionIds);
}

void TaskService::retainRepositoriesForCollections(const QList<Collection> &collections) const
{
    m_impl->calendarItems.retainRepositoriesForCollections(collections);
}

bool TaskService::rollForwardTaskTo(TaskSnapshot *task, const QDate &today)
{
    if (!task || task->todo.isNull() || task->todo->isCompleted() || task->todo->recurs())
    {
        return false;
    }
    const KCalendarCore::Todo::Ptr currentTodo = CalendarSnapshot::cloneTodo(task->todo);
    if (!CalendarUtils::isRollForwardEnabled(currentTodo))
    {
        return false;
    }
    const QDateTime due = task->todo->dtDue();
    if (!due.isValid() || due.date() >= today)
    {
        return false;
    }

    KCalendarCore::Todo::Ptr updatedTodo = CalendarSnapshot::cloneTodo(task->todo);
    if (updatedTodo.isNull())
    {
        return false;
    }
    if (!CalendarUtils::originalDueDate(updatedTodo).isValid())
    {
        CalendarUtils::setOriginalDueDate(updatedTodo, due.date());
    }
    QDateTime newDue = due;
    newDue.setDate(today);
    updatedTodo->setDtDue(newDue);
    task->todo = CalendarSnapshot::todoSnapshot(updatedTodo);
    return true;
}

QList<TaskSnapshot> TaskService::taskSnapshots(QList<ReadFailure> *readFailures) const
{
    QList<TaskSnapshot> taskList;
    for (const Collection &collection : m_impl->collections.calendarList())
    {
        const CalendarObjectRepository repository(collection, m_impl->vdirIo);
        if (!repository.isValid())
        {
            continue;
        }
        for (const CalendarObjectRepository::ReadResult &readResult : repository.readObjects())
        {
            if (!readResult.isOk())
            {
                qWarning() << "Skipping calendar item" << collection.id << readResult.object.storage.href
                           << storageStatusName(readResult.status);
                if (readFailures)
                {
                    readFailures->append(readFailureForCalendarItem(collection.id, readResult));
                }
                continue;
            }
            const CalendarObject &object = readResult.object;
            const KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(object);
            if (!CalendarObjectUtils::isSupportedCalendar(calendar) || calendar->rawTodos().isEmpty())
            {
                continue;
            }
            for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
            {
                if (todo.isNull())
                {
                    continue;
                }
                const QString uid = todo->uid().isEmpty() ? object.uid : todo->uid();
                taskList.append(TaskSnapshot{
                    object.storage, uid, CalendarSnapshot::todoSnapshot(CalendarSnapshot::cloneTodo(todo))});
            }
        }
    }

    sortTaskSnapshots(&taskList);
    return taskList;
}

TaskService::TaskSaveResult TaskService::addTask(const TaskSnapshot &task, const QString &collectionId) const
{
    TaskSaveResult result;
    result.snapshot = task;
    KCalendarCore::Todo::Ptr storedTodo =
        task.todo.isNull() ? KCalendarCore::Todo::Ptr(new KCalendarCore::Todo) : CalendarSnapshot::cloneTodo(task.todo);
    if (storedTodo.isNull())
    {
        storedTodo.reset(new KCalendarCore::Todo);
    }

    if (!storedTodo->created().isValid())
    {
        storedTodo->setCreated(QDateTime::currentDateTimeUtc());
    }

    const QString originalUid = storedTodo->uid();
    const bool organizerAuthoredUid = originalUid.isEmpty();
    const int attempts = organizerAuthoredUid ? 2 : 1;
    StorageStatus lastStatus = StorageStatus::IoError;
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        const QString uid = organizerAuthoredUid ? Vdir::randomUid() : originalUid;
        if (uid.isEmpty())
        {
            result.status = StorageStatus::Unsupported;
            return result;
        }
        storedTodo->setUid(uid);

        CalendarObject object;
        object.storage.collectionId = collectionId;
        object.uid = uid;
        object.payload = CalendarSnapshot::todoSnapshot(CalendarSnapshot::cloneTodo(storedTodo));
        const StorageResult<CalendarObject> createResult = m_impl->calendarItems.addObject(object);
        if (createResult.isOk())
        {
            object = createResult.snapshot;
            TaskSnapshot savedTask = task;
            savedTask.storage = object.storage;
            savedTask.uid = object.uid;
            const KCalendarCore::MemoryCalendar::Ptr savedCalendar = CalendarSnapshot::calendarForObject(object);
            if (!savedCalendar.isNull() && !savedCalendar->rawTodos().isEmpty())
            {
                savedTask.todo = CalendarSnapshot::todoSnapshot(savedCalendar->rawTodos().constFirst());
            }
            result.status = StorageStatus::Ok;
            result.snapshot = savedTask;
            return result;
        }
        lastStatus = createResult.status;
    }
    result.status = lastStatus;
    return result;
}

TaskService::TaskSaveResult TaskService::updateTask(const TaskSnapshot &task) const
{
    TaskSaveResult result;
    result.snapshot = task;
    if (task.todo.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    WritableCalendarItem item = m_impl->calendarItems.writableItemForUpdate(
        task.storage.collectionId, task.storage.href, task.storage.etag, task.uid);
    if (!item.isValid())
    {
        result.status = item.status;
        return result;
    }
    KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(item.object);
    if (calendar.isNull() || calendar->rawTodos().isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const KCalendarCore::Todo::Ptr storedTodo = todoForUid(calendar, item.object.uid);
    if (storedTodo.isNull())
    {
        result.status = StorageStatus::NotFound;
        return result;
    }
    KCalendarCore::Todo::Ptr editedTodo = CalendarSnapshot::cloneTodo(task.todo);
    if (editedTodo.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    if (editedTodo->uid().isEmpty())
    {
        editedTodo->setUid(item.object.uid);
    }
    if (editedTodo->uid() != item.object.uid)
    {
        result.status = StorageStatus::Conflict;
        return result;
    }

    if (!calendar->deleteTodo(storedTodo) || !calendar->addTodo(editedTodo))
    {
        result.status = StorageStatus::IoError;
        return result;
    }
    item.object = CalendarSnapshot::calendarObjectSnapshot(
        item.object.storage, item.object.uid, calendar, CalendarSnapshot::PayloadShape::Todo);
    const StorageResult<CalendarObject> updateResult = m_impl->calendarItems.replaceWritableItem(item);
    if (!updateResult.isOk())
    {
        result.status = updateResult.status;
        return result;
    }
    item.object = updateResult.snapshot;

    TaskSnapshot savedTask = task;
    savedTask.storage = item.object.storage;
    savedTask.uid = item.object.uid;
    const KCalendarCore::Todo::Ptr updatedTodo =
        todoForUid(CalendarSnapshot::calendarForObject(item.object), item.object.uid);
    if (!updatedTodo.isNull())
    {
        savedTask.todo = CalendarSnapshot::todoSnapshot(updatedTodo);
    }
    result.status = StorageStatus::Ok;
    result.snapshot = savedTask;
    return result;
}

TaskService::TaskMoveResult TaskService::moveTask(const TaskSnapshot &task,
                                                  const QString &destinationCollectionId) const
{
    if (task.storage.collectionId == destinationCollectionId)
    {
        const StorageRef sourceStorage = task.storage;
        const TaskSaveResult updateResult = updateTask(task);
        TaskMoveResult result;
        result.snapshot = updateResult.snapshot;
        result.move = MoveOutcome::update(UpdateOutcome{
            updateResult.status, sourceStorage, updateResult.isOk() ? updateResult.snapshot.storage : task.storage});
        return result;
    }
    const auto preconditionFailed = [&task, &destinationCollectionId](StorageStatus status) {
        TaskMoveResult result;
        result.snapshot = task;
        StorageRef destination;
        destination.collectionId = destinationCollectionId;
        result.move = MoveOutcome::preconditionFailed(status, task.storage, destination);
        return result;
    };
    if (task.todo.isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }

    const WritableCalendarItem source = m_impl->calendarItems.writableItemForUpdate(
        task.storage.collectionId, task.storage.href, task.storage.etag, task.uid);
    if (!source.isValid())
    {
        return preconditionFailed(source.status);
    }

    const std::optional<Collection> destinationCollection =
        m_impl->calendarItems.calendarForWrite(destinationCollectionId);
    if (!destinationCollection)
    {
        return preconditionFailed(m_impl->calendarItems.calendarWriteFailureStatus(destinationCollectionId));
    }
    if (!CalendarObjectRepository(*destinationCollection, m_impl->vdirIo).isValid())
    {
        return preconditionFailed(StorageStatus::IoError);
    }

    KCalendarCore::MemoryCalendar::Ptr sourceCalendar = CalendarSnapshot::calendarForObject(source.object);
    if (sourceCalendar.isNull() || !CalendarObjectUtils::isSupportedCalendar(sourceCalendar) ||
        sourceCalendar->rawTodos().isEmpty())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    const QString uid = CalendarObjectUtils::calendarUid(sourceCalendar, task.uid);
    if (uid.isEmpty())
    {
        return preconditionFailed(StorageStatus::NotFound);
    }
    KCalendarCore::Todo::Ptr editedTodo = CalendarSnapshot::cloneTodo(task.todo);
    if (editedTodo.isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    if (editedTodo->uid().isEmpty())
    {
        editedTodo->setUid(uid);
    }

    const KCalendarCore::Todo::List storedTodos = sourceCalendar->rawTodos();
    if (storedTodos.size() != 1 || storedTodos.constFirst().isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    if (!sourceCalendar->deleteTodo(storedTodos.constFirst()) || !sourceCalendar->addTodo(editedTodo))
    {
        return preconditionFailed(StorageStatus::IoError);
    }

    CalendarObject inserted;
    inserted.storage.collectionId = destinationCollectionId;
    inserted.uid = editedTodo->uid();
    inserted = CalendarSnapshot::calendarObjectSnapshot(
        inserted.storage, inserted.uid, sourceCalendar, CalendarSnapshot::PayloadShape::Todo);
    const StorageResult<CalendarObject> createResult = m_impl->calendarItems.addObject(inserted);
    if (!createResult.isOk())
    {
        TaskMoveResult result;
        result.snapshot = task;
        result.move = MoveOutcome::destinationCreateFailed(
            createResult.status, source.object.storage, createResult.snapshot.storage);
        return result;
    }
    inserted = createResult.snapshot;

    TaskMoveResult result;
    result.snapshot = task;
    result.move = m_impl->calendarItems.commitCrossCollectionMove(source, destinationCollection, inserted.storage);
    if (result.move.sourceRemoveStatus() != StorageStatus::Ok)
    {
        qWarning() << "Could not remove moved task item" << storageRefDescription(result.move.sourceStorage())
                   << storageStatusName(result.move.sourceRemoveStatus());
    }
    if (result.move.rollbackFailed())
    {
        qWarning(storageLog) << "Could not roll back moved task item"
                             << storageRefDescription(result.move.destinationStorage())
                             << storageStatusName(result.move.rollbackStatus().value_or(StorageStatus::IoError));
    }
    if (result.move.succeededAndCleanedUp())
    {
        TaskSnapshot movedTask = task;
        movedTask.storage = inserted.storage;
        movedTask.uid = inserted.uid;
        const KCalendarCore::MemoryCalendar::Ptr insertedCalendar = CalendarSnapshot::calendarForObject(inserted);
        if (!insertedCalendar.isNull() && !insertedCalendar->rawTodos().isEmpty())
        {
            movedTask.todo = CalendarSnapshot::todoSnapshot(insertedCalendar->rawTodos().constFirst());
        }
        result.snapshot = movedTask;
    }
    return result;
}

StorageStatus TaskService::deleteTask(const TaskSnapshot &task) const
{
    return deleteTask(task.storage, task.uid);
}

StorageStatus TaskService::deleteTask(const StorageRef &storage, const QString &uid) const
{
    WritableCalendarItem item =
        m_impl->calendarItems.writableItemForUpdate(storage.collectionId, storage.href, storage.etag, uid);
    if (!item.isValid())
    {
        return item.status;
    }
    KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(item.object);
    if (calendar.isNull() || calendar->rawTodos().isEmpty())
    {
        return StorageStatus::Unsupported;
    }

    const KCalendarCore::Todo::Ptr todo = todoForUid(calendar, item.object.uid);
    if (todo.isNull() || !calendar->deleteTodo(todo))
    {
        return todo.isNull() ? StorageStatus::NotFound : StorageStatus::IoError;
    }
    if (!calendarHasIncidences(calendar))
    {
        const StorageStatus removeStatus =
            CalendarObjectRepository(*item.collection, m_impl->vdirIo).remove(item.object.storage);
        if (removeStatus != StorageStatus::Ok)
        {
            qWarning() << "Could not remove task item" << item.object.storage.href << storageStatusName(removeStatus);
            return removeStatus;
        }
        return StorageStatus::Ok;
    }

    item.object.uid = CalendarObjectUtils::calendarUid(calendar, QString());
    item.object = CalendarSnapshot::calendarObjectSnapshot(
        item.object.storage, item.object.uid, calendar, CalendarSnapshot::PayloadShape::Todo);
    return m_impl->calendarItems.replaceWritableItem(item).status;
}

QFuture<TaskService::TaskSaveResult> TaskService::addTaskAsync(const TaskSnapshot &task,
                                                               const QString &collectionId) const
{
    const std::optional<Collection> collection = m_impl->collections.calendarForWrite(collectionId);
    if (!collection)
    {
        return completedFuture(taskSaveFailure(m_impl->calendarItems.calendarWriteFailureStatus(collectionId), task));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(taskSaveFailure(StorageStatus::IoError, task));
    }
    return m_impl->vdirIo.submit(path, QStringLiteral("task add"), taskSaveIoFailure(), [this, task, collectionId] {
        return addTask(task, collectionId);
    });
}

QFuture<TaskService::TaskSaveResult> TaskService::updateTaskAsync(const TaskSnapshot &task) const
{
    const std::optional<Collection> collection = m_impl->collections.calendarForRead(task.storage.collectionId);
    if (!collection)
    {
        return completedFuture(taskSaveFailure(StorageStatus::NotFound, task));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(taskSaveFailure(StorageStatus::IoError, task));
    }
    return m_impl->vdirIo.submit(
        path, QStringLiteral("task update"), taskSaveIoFailure(), [this, task] { return updateTask(task); });
}

QFuture<TaskService::TaskMoveResult> TaskService::moveTaskAsync(const TaskSnapshot &task,
                                                                const QString &destinationCollectionId) const
{
    const std::optional<Collection> source = m_impl->collections.calendarForRead(task.storage.collectionId);
    if (!source)
    {
        return completedFuture(taskMoveFailure(StorageStatus::NotFound, task, destinationCollectionId));
    }

    std::optional<Collection> destination;
    if (task.storage.collectionId != destinationCollectionId)
    {
        destination = m_impl->collections.calendarForWrite(destinationCollectionId);
    }
    const VdirPath path = firstIoPathInLockOrder({source, destination});
    if (!path.isValid())
    {
        return completedFuture(taskMoveFailure(StorageStatus::IoError, task, destinationCollectionId));
    }
    return m_impl->vdirIo.submit(path, QStringLiteral("task move"), taskMoveIoFailure(), [this, task, destinationCollectionId] {
        return moveTask(task, destinationCollectionId);
    });
}

QFuture<StorageStatus> TaskService::deleteTaskAsync(const TaskSnapshot &task) const
{
    return deleteTaskAsync(task.storage, task.uid);
}

QFuture<StorageStatus> TaskService::deleteTaskAsync(const StorageRef &storage, const QString &uid) const
{
    const std::optional<Collection> collection = m_impl->collections.calendarForRead(storage.collectionId);
    if (!collection)
    {
        return completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return m_impl->vdirIo.submit(path, QStringLiteral("task delete"), StorageStatus::IoError, [this, storage, uid] {
        return deleteTask(storage, uid);
    });
}
