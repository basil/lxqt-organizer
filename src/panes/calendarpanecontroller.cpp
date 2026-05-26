#include "calendarpanecontroller.h"

#include "eventreader.h"
#include "eventservice.h"
#include "calendareditormapper.h"
#include "collectioncatalog.h"
#include "collectionpicker.h"
#include "collectionservice.h"
#include "reloadcoordinator.h"
#include "eventdialog.h"
#include "taskdialog.h"
#include "futurewatcher.h"
#include "storageerrormessages.h"
#include "tasklistmodel.h"
#include "taskservice.h"
#include "windowcontext.h"

#include <QMessageBox>
#include <QTimer>

namespace {

bool operationSucceeded(StorageStatus status)
{
    return status == StorageStatus::Ok;
}

QString eventSummary(const EventOccurrence &event)
{
    return CalendarSnapshot::eventDisplaySnapshot(event).summary;
}

QDate firstDateOfMonth(int year, int month)
{
    return QDate(year, month, 1);
}

QDate lastDateOfMonth(int year, int month)
{
    const QDate first = firstDateOfMonth(year, month);
    return first.isValid() ? first.addMonths(1).addDays(-1) : QDate();
}

} // namespace

CalendarPaneController::CalendarPaneController(CalendarPane *pane, const CalendarPane::Deps &deps, QObject *parent)
    : QObject(parent)
    , m_pane(pane)
    , m_deps(deps)
{
    if (!m_pane)
    {
        return;
    }
    connect(m_pane, &CalendarPane::newEventRequested, this, &CalendarPaneController::newEvent);
    connect(m_pane, &CalendarPane::eventEditRequested, this, &CalendarPaneController::updateEvent);
    connect(
        m_pane, &CalendarPane::eventRescheduleRequested, this, &CalendarPaneController::rescheduleEvent);
    connect(m_pane, &CalendarPane::quickTaskAddRequested, this, &CalendarPaneController::quickAddTask);
    connect(m_pane, &CalendarPane::newTaskRequested, this, &CalendarPaneController::newTask);
    connect(m_pane, &CalendarPane::taskEditRequested, this, &CalendarPaneController::editTask);
    connect(m_pane, &CalendarPane::taskDeleteRequested, this, &CalendarPaneController::deleteTaskWithPrompt);
    connect(
        m_pane, &CalendarPane::eventDeleteRequested, this, &CalendarPaneController::deleteEventWithPrompt);
    connect(
        m_pane, &CalendarPane::eventCompletionRequested, this, &CalendarPaneController::setEventCompleted);
    connect(m_pane, &CalendarPane::taskCompletionSaveRequested, this, &CalendarPaneController::saveTaskInlineEdit);
}

void CalendarPaneController::newEvent(const QTime &initialStartTime, const QTime &initialEndTime)
{
    if (!m_pane || !m_deps.eventService || !m_deps.eventReader)
    {
        return;
    }
    const CollectionSelection collectionSelection = writableCalendarCollectionSelection();
    if (collectionSelection.options.isEmpty())
    {
        warnNoWritableCalendar();
        return;
    }

    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    EventDialog::State dialogState;
    dialogState.data = m_deps.eventReader->defaultEventEditorData(m_pane->selectedDate(), currentLocale);
    dialogState.collectionOptions = collectionSelection.options;
    dialogState.currentCollectionIndex = collectionSelection.currentIndex;
    dialogState.locale = currentLocale;
    if (initialStartTime.isValid() && initialEndTime.isValid() && initialStartTime < initialEndTime)
    {
        dialogState.data.startTime = initialStartTime;
        dialogState.data.endTime = initialEndTime;
    }
    EventDialog eventDialog(m_pane, dialogState);
    eventDialog.setModal(true);
    if (eventDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const EventFields eventData = eventDialog.data();
    m_pane->setSelectedDate(eventData.date);
    FutureWatcher::watch(m_pane,
                               m_deps.eventService->addEventAsync(eventData),
                               [this](const EventService::EventAddResult &result) {
                                   if (!operationSucceeded(result.status))
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("event"), result.status));
                                       return;
                                   }
                                   reloadCalendar();
                               });
}

void CalendarPaneController::updateEvent(const EventOccurrence &selectedEvent)
{
    if (!m_pane || !m_deps.eventService || !m_deps.eventReader || !m_deps.collectionService)
    {
        return;
    }
    EventOccurrence currentEvent = selectedEvent;
    if (currentEvent.ref.storage.href.isEmpty() || !CalendarSnapshot::hasEventSnapshot(currentEvent))
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load event."));
        reloadCalendar();
        return;
    }
    if (!m_deps.collectionService->isCalendarWritable(currentEvent.ref.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This event belongs to a read-only or unavailable collection."));
        reloadCalendar();
        return;
    }
    const CollectionSelection collectionSelection =
        writableCalendarCollectionSelection(currentEvent.ref.storage.collectionId);
    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    EventDialog::State dialogState;
    dialogState.data = m_deps.eventReader->editorDataForOccurrence(currentEvent, currentLocale);
    dialogState.collectionOptions = collectionSelection.options;
    dialogState.currentCollectionIndex = collectionSelection.currentIndex;
    dialogState.locale = currentLocale;
    dialogState.mode = EventDialog::Mode::Edit;

    EventDialog eventDialog(m_pane, dialogState);
    eventDialog.setModal(true);
    if (eventDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const EventFields eventData = eventDialog.data();
    m_pane->setSelectedDate(eventData.date);
    const QString destinationCollectionId = eventData.collectionId.isEmpty()
                                                ? currentEvent.ref.storage.collectionId
                                                : eventData.collectionId;
    const bool moving = destinationCollectionId != currentEvent.ref.storage.collectionId;
    if (moving && !m_deps.collectionService->isCalendarWritable(destinationCollectionId))
    {
        warnReadOnlyCalendar();
        reloadCalendar();
        return;
    }

    if (moving)
    {
        FutureWatcher::watch(m_pane,
                                   m_deps.eventService->moveEventAsync(
                                       currentEvent, eventData, destinationCollectionId),
                                   [this](const EventService::EventMoveResult &moveResult) {
                                       if (!moveResult.succeededAndCleanedUp())
                                       {
                                           QMessageBox::warning(m_pane,
                                                                tr("Organizer"),
                                                                StorageErrorMessages::eventSaveFailureMessage(
                                                                    tr("event"), moveResult.move));
                                           reloadCalendar();
                                           return;
                                       }
                                       reloadCalendar();
                                   });
        return;
    }

    FutureWatcher::watch(m_pane,
                               m_deps.eventService->updateEventAsync(currentEvent, eventData),
                               [this](const EventService::EventUpdateResult &updateResult) {
                                   if (!updateResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("event"), updateResult.status));
                                       reloadCalendar();
                                       return;
                                   }
                                   reloadCalendar();
                               });
}

void CalendarPaneController::rescheduleEvent(const EventOccurrence &currentEvent,
                                                   const QTime &startTime,
                                                   const QTime &endTime)
{
    if (!m_pane || !m_deps.eventService || !m_deps.collectionService || !m_deps.eventReader)
    {
        return;
    }
    if (currentEvent.ref.storage.href.isEmpty() || !CalendarSnapshot::hasEventSnapshot(currentEvent))
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load event."));
        reloadCalendar();
        return;
    }
    if (!startTime.isValid() || !endTime.isValid() || startTime >= endTime)
    {
        reloadCalendar();
        return;
    }
    if (!m_deps.collectionService->isCalendarWritable(currentEvent.ref.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This event belongs to a read-only or unavailable collection."));
        reloadCalendar();
        return;
    }

    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    EventFields eventData = m_deps.eventReader->editorDataForOccurrence(currentEvent, currentLocale);
    eventData.date = currentEvent.start.date();
    eventData.startTime = startTime;
    eventData.endTime = endTime;
    FutureWatcher::watch(m_pane,
                               m_deps.eventService->updateEventAsync(currentEvent, eventData),
                               [this](const EventService::EventUpdateResult &updateResult) {
                                   if (!updateResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("event"), updateResult.status));
                                   }
                                   reloadCalendar();
                               });
}

void CalendarPaneController::quickAddTask(const QString &title)
{
    if (!m_pane || !m_deps.taskService)
    {
        return;
    }
    const QString trimmedTitle = title.trimmed();
    if (trimmedTitle.isEmpty())
    {
        return;
    }
    const CollectionSelection collectionSelection = writableCalendarCollectionSelection();
    if (collectionSelection.options.isEmpty())
    {
        warnNoWritableCalendar();
        return;
    }

    TaskFields taskData;
    taskData.title = trimmedTitle;
    TaskSnapshot task;
    task.todo = CalendarSnapshot::todoSnapshot(CalendarEditorMapper::createTodo(taskData));

    FutureWatcher::watch(
        m_pane,
        m_deps.taskService->addTaskAsync(task, collectionSelection.options.at(collectionSelection.currentIndex).second),
        [this](const TaskService::TaskSaveResult &saveResult) {
            if (!saveResult.isOk())
            {
                QMessageBox::warning(
                    m_pane,
                    tr("Organizer"),
                    StorageErrorMessages::operationFailureMessage(tr("save"), tr("task"), saveResult.status));
                reloadCalendar();
                return;
            }
            reloadCalendar();
        });
}

void CalendarPaneController::newTask()
{
    if (!m_pane || !m_deps.taskService)
    {
        return;
    }
    const CollectionSelection collectionSelection = writableCalendarCollectionSelection();
    if (collectionSelection.options.isEmpty())
    {
        warnNoWritableCalendar();
        return;
    }

    TaskFields taskData;
    TaskSnapshot task;
    task.todo = CalendarSnapshot::todoSnapshot(CalendarEditorMapper::createTodo(taskData));
    QString collectionId;
    if (!editTaskInDialog(
            &task, tr("New Task"), collectionSelection.options, collectionSelection.currentIndex, &collectionId))
    {
        return;
    }

    FutureWatcher::watch(m_pane,
                               m_deps.taskService->addTaskAsync(task, collectionId),
                               [this](const TaskService::TaskSaveResult &saveResult) {
                                   if (!saveResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("task"), saveResult.status));
                                       reloadCalendar();
                                       return;
                                   }
                                   reloadCalendar();
                               });
}

void CalendarPaneController::editTask(const TaskSnapshot &task)
{
    if (!m_pane || !m_deps.taskService || !m_deps.collectionService)
    {
        return;
    }
    if (!task.storage.isValid() || task.todo.isNull())
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load task."));
        reloadCalendar();
        return;
    }
    if (!m_deps.collectionService->isCalendarWritable(task.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This task belongs to a read-only or unavailable collection."));
        reloadCalendar();
        return;
    }

    const CollectionSelection collectionSelection = writableCalendarCollectionSelection(task.storage.collectionId);
    TaskSnapshot editedTask = CalendarSnapshot::cloneTaskSnapshot(task);
    QString collectionId = task.storage.collectionId;
    if (!editTaskInDialog(
            &editedTask, tr("Edit Task"), collectionSelection.options, collectionSelection.currentIndex, &collectionId))
    {
        return;
    }

    if (!collectionId.isEmpty() && collectionId != editedTask.storage.collectionId &&
        !m_deps.collectionService->isCalendarWritable(collectionId))
    {
        warnReadOnlyCalendar();
        reloadCalendar();
        return;
    }

    const bool moving = !collectionId.isEmpty() && collectionId != editedTask.storage.collectionId;
    if (moving)
    {
        FutureWatcher::watch(
            m_pane,
            m_deps.taskService->moveTaskAsync(editedTask, collectionId),
            [this](const TaskService::TaskMoveResult &moveResult) {
                if (!moveResult.succeededAndCleanedUp())
                {
                    QMessageBox::warning(
                        m_pane, tr("Organizer"), StorageErrorMessages::moveFailureMessage(tr("task"), moveResult.move));
                    reloadCalendar();
                    return;
                }
                reloadCalendar();
            });
        return;
    }
    FutureWatcher::watch(m_pane,
                               m_deps.taskService->updateTaskAsync(editedTask),
                               [this](const TaskService::TaskSaveResult &updateResult) {
                                   if (!updateResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("task"), updateResult.status));
                                       reloadCalendar();
                                       return;
                                   }
                                   reloadCalendar();
                               });
}

void CalendarPaneController::deleteTaskWithPrompt(const TaskSnapshot &task)
{
    if (!m_pane || !m_deps.taskService || !m_deps.collectionService)
    {
        return;
    }
    if (!task.storage.isValid() || task.todo.isNull())
    {
        QMessageBox::information(m_pane, tr("Organizer"), tr("Select a task or event to delete."));
        return;
    }
    if (!m_deps.collectionService->isCalendarWritable(task.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This task belongs to a read-only or unavailable collection."));
        reloadCalendar();
        return;
    }

    QString summary = task.todo->summary();
    if (summary.isEmpty())
    {
        summary = tr("selected task");
    }
    const int answer = QMessageBox::warning(m_pane,
                                            tr("Organizer"),
                                            tr("Delete task \"%1\"?").arg(summary),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (answer != QMessageBox::Yes)
    {
        return;
    }

    FutureWatcher::watch(m_pane, m_deps.taskService->deleteTaskAsync(task), [this](StorageStatus deleteStatus) {
        if (!operationSucceeded(deleteStatus))
        {
            QMessageBox::warning(m_pane,
                                 tr("Organizer"),
                                 StorageErrorMessages::operationFailureMessage(tr("delete"), tr("task"), deleteStatus));
            reloadCalendar();
            return;
        }
        reloadCalendar();
    });
}

void CalendarPaneController::deleteEventWithPrompt(const EventOccurrence &event)
{
    if (!m_pane || !m_deps.eventService || !m_deps.eventReader || !m_deps.collectionService)
    {
        return;
    }
    if (event.ref.storage.href.isEmpty() || !CalendarSnapshot::hasEventSnapshot(event))
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load event."));
        reloadCalendar();
        return;
    }
    if (!m_deps.collectionService->isCalendarWritable(event.ref.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This event belongs to a read-only or unavailable collection."));
        reloadCalendar();
        return;
    }

    QString summary = eventSummary(event);
    if (summary.isEmpty())
    {
        summary = tr("selected event");
    }
    const QString message = tr("Delete event \"%1\"?").arg(summary);
    const int answer =
        QMessageBox::warning(m_pane, tr("Organizer"), message, QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
    {
        return;
    }

    auto future = m_deps.eventService->deleteEventAsync(event.ref);
    FutureWatcher::watch(m_pane, future, [this](StorageStatus deleteStatus) {
        if (!operationSucceeded(deleteStatus))
        {
            QMessageBox::warning(
                m_pane,
                tr("Organizer"),
                StorageErrorMessages::operationFailureMessage(tr("delete"), tr("event"), deleteStatus));
            reloadCalendar();
            return;
        }
        reloadCalendar();
    });
}

void CalendarPaneController::setEventCompleted(const EventOccurrence &event, bool completed)
{
    if (!m_pane || !m_deps.eventService || !m_deps.collectionService || !m_deps.eventReader)
    {
        return;
    }
    if (event.ref.storage.href.isEmpty() || !CalendarSnapshot::hasEventSnapshot(event))
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load event."));
        reloadCalendar();
        return;
    }
    if (!m_deps.collectionService->isCalendarWritable(event.ref.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This event belongs to a read-only or unavailable collection."));
        reloadCalendar();
        return;
    }

    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    EventFields eventData = m_deps.eventReader->editorDataForOccurrence(event, currentLocale);
    eventData.completed = completed;
    FutureWatcher::watch(m_pane,
                               m_deps.eventService->updateEventAsync(event, eventData),
                               [this](const EventService::EventUpdateResult &updateResult) {
                                   if (!updateResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("event"), updateResult.status));
                                       reloadCalendar();
                                       return;
                                   }
                                   reloadCalendar();
                               });
}

void CalendarPaneController::saveTaskInlineEdit(int row, const TaskSnapshot &task)
{
    if (!m_pane || !m_deps.taskService)
    {
        return;
    }
    FutureWatcher::watch(
        m_pane, m_deps.taskService->updateTaskAsync(task), [this, row](const TaskService::TaskSaveResult &saveResult) {
            if (!saveResult.isOk())
            {
                QMessageBox::warning(
                    m_pane,
                    tr("Organizer"),
                    StorageErrorMessages::operationFailureMessage(tr("save"), tr("task"), saveResult.status));
                reloadCalendar();
                return;
            }
            if (m_pane && m_pane->taskListModel())
            {
                m_pane->taskListModel()->replaceTaskSnapshot(row, saveResult.snapshot);
            }
            if (m_deps.reloads)
            {
                QTimer::singleShot(0, m_deps.reloads, &ReloadCoordinator::reloadCalendar);
            }
        });
}

bool CalendarPaneController::editTaskInDialog(TaskSnapshot *task,
                                              const QString &windowTitle,
                                              const QList<QPair<QString, QString>> &collectionOptions,
                                              int currentCollectionIndex,
                                              QString *collectionId)
{
    if (!m_pane || !task || task->todo.isNull())
    {
        return false;
    }

    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    TaskDialog::State dialogState;
    dialogState.data = CalendarEditorMapper::fromTaskSnapshot(*task, m_pane->selectedDate(), currentLocale);
    dialogState.windowTitle = windowTitle;
    dialogState.collectionOptions = collectionOptions;
    dialogState.currentCollectionIndex = currentCollectionIndex;
    dialogState.locale = currentLocale;

    TaskDialog taskDialog(m_pane, dialogState);
    if (taskDialog.exec() != QDialog::Accepted)
    {
        return false;
    }

    const TaskFields taskData = taskDialog.data();
    CalendarEditorMapper::applyToTaskSnapshot(task, taskData);
    if (collectionId)
    {
        *collectionId = taskData.collectionId;
    }
    return true;
}

CollectionSelection
CalendarPaneController::writableCalendarCollectionSelection(const QString &currentCollectionId) const
{
    if (!m_deps.collectionService)
    {
        return {};
    }
    const std::shared_ptr<const CollectionCatalog> catalog = m_deps.collectionService->catalogSnapshot();
    if (!catalog)
    {
        return {};
    }
    return CollectionPicker::writableCollectionSelection(*catalog, CollectionKind::Calendar, currentCollectionId);
}

void CalendarPaneController::reloadCalendar()
{
    if (m_deps.reloads && m_pane)
    {
        const QDate date = m_pane->selectedDate().isValid() ? m_pane->selectedDate() : QDate::currentDate();
        m_deps.reloads->setCalendarWindow(firstDateOfMonth(date.year(), date.month()),
                                          lastDateOfMonth(date.year(), date.month()),
                                          QDate::currentDate());
        m_deps.reloads->reloadCalendar();
    }
}

void CalendarPaneController::warnNoWritableCalendar() const
{
    QMessageBox::warning(m_pane, tr("Organizer"), tr("No writable calendar collection is available."));
}

void CalendarPaneController::warnReadOnlyCalendar() const
{
    QMessageBox::warning(m_pane, tr("Organizer"), tr("This collection is read-only or unavailable."));
}
