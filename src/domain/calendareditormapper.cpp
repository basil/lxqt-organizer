#include "calendareditormapper.h"

#include "calendarsnapshot_p.h"
#include "eventdatetime.h"
#include "eventpatcher.h"
#include "incidencefields.h"
#include "todopatcher.h"

#include <QCoreApplication>
#include <QUrl>

QString EventFields::validationError() const
{
    if (title.trimmed().isEmpty() || location.trimmed().isEmpty())
    {
        return QCoreApplication::translate("EventFields", "Must enter a title and location");
    }
    if (!allDay && (!startTime.isValid() || !endTime.isValid() || startTime >= endTime))
    {
        return QCoreApplication::translate("EventFields", "End time must be after start time");
    }
    return QString();
}

QString TaskFields::validationError() const
{
    if (title.trimmed().isEmpty())
    {
        return QCoreApplication::translate("TaskFields", "Must enter a title");
    }
    return QString();
}

namespace CalendarEditorMapper {

EventFields defaultEvent(const QDate &date, const QLocale &locale)
{
    const QDate eventDate = date.isValid() ? date : QDate::currentDate();
    const QTime now = QTime::currentTime();

    EventFields data;
    data.date = eventDate;
    data.startTime = now < QTime(23, 0) ? now : QTime(23, 0);
    data.endTime = now.addSecs(60 * 60);
    if (data.endTime <= data.startTime)
    {
        data.endTime = QTime(23, 59);
    }
    Q_UNUSED(locale);
    return data;
}

EventFields fromEventOccurrence(const EventOccurrence &event, const QLocale &locale)
{
    EventFields data;
    const EventDisplaySnapshot display = CalendarSnapshot::eventDisplaySnapshot(event);
    if (!CalendarSnapshot::hasEventSnapshot(event))
    {
        return data;
    }

    data.title = display.summary;
    data.location = display.location;
    data.description = display.description;
    data.url = display.url.toString();
    data.attachmentUri = display.attachmentUri;
    data.timeZoneId = display.timeZoneId;
    data.collectionId = event.ref.storage.collectionId;
    data.highlightMode = display.highlightMode;
    data.priority = display.priority;
    data.completed = display.completed;

    const QDateTime start = display.start;
    const QDateTime end = display.end;
    data.date = start.date().isValid() ? start.date() : event.start.date();
    data.startTime = start.time().isValid() ? start.time() : event.start.time();
    data.endTime = end.time().isValid() ? end.time() : event.end.time();
    data.allDay = display.allDay;
    Q_UNUSED(locale);
    return data;
}

KCalendarCore::Event::Ptr createEvent(const EventFields &data)
{
    KCalendarCore::Event::Ptr event = EventDateTime::createEvent();
    EventPatcher::applyToEvent(event, data);
    return event;
}

TaskFields fromTaskSnapshot(const TaskSnapshot &task, const QDate &defaultDueDate, const QLocale &locale)
{
    TaskFields data;
    const KCalendarCore::Todo::Ptr todo = CalendarSnapshot::cloneTodo(task.todo);
    if (todo.isNull())
    {
        QDate dueDate = defaultDueDate.isValid() ? defaultDueDate : QDate::currentDate();
        data.due = QDateTime(dueDate, QTime(9, 0));
        Q_UNUSED(locale);
        return data;
    }

    data.title = todo->summary().trimmed();
    data.description = todo->description().trimmed();
    data.collectionId = task.storage.collectionId;
    data.highlightMode = CalendarUtils::highlightMode(todo.dynamicCast<KCalendarCore::Incidence>());
    data.hasDue = todo->hasDueDate();

    const QDateTime dueDateTime = data.hasDue ? todo->dtDue() : QDateTime();
    QDate dueDate = data.hasDue ? dueDateTime.date() : defaultDueDate;
    if (!dueDate.isValid())
    {
        dueDate = QDate::currentDate();
    }
    const QTime dueTime = data.hasDue && dueDateTime.time().isValid() ? dueDateTime.time() : QTime(9, 0);
    data.due = QDateTime(dueDate, dueTime);

    data.priority = todo->priority();
    data.completed = todo->isCompleted();
    data.rollForward = CalendarUtils::isRollForwardEnabled(todo);
    Q_UNUSED(locale);
    return data;
}

void applyToTodo(const KCalendarCore::Todo::Ptr &todo, const TaskFields &data)
{
    TodoPatcher::applyToTodo(todo, data);
}

KCalendarCore::Todo::Ptr createTodo(const TaskFields &data)
{
    KCalendarCore::Todo::Ptr todo(new KCalendarCore::Todo);
    applyToTodo(todo, data);
    return todo;
}

void applyToTaskSnapshot(TaskSnapshot *task, const TaskFields &data)
{
    if (!task || task->todo.isNull())
    {
        return;
    }

    KCalendarCore::Todo::Ptr todo = CalendarSnapshot::cloneTodo(task->todo);
    applyToTodo(todo, data);
    task->todo = CalendarSnapshot::todoSnapshot(todo);
}

} // namespace CalendarEditorMapper
