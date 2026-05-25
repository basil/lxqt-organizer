#include "calendareditormapper.h"

#include "calendarsnapshot_p.h"
#include "calendarutils.h"
#include "eventpatcher.h"

#include <QCoreApplication>
#include <QTimeZone>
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

namespace {

QDateTime editedTaskDueDateTime(const QDateTime &due, const QDateTime &previous)
{
    if (!due.isValid() || !previous.isValid())
    {
        return due;
    }

    if (previous.timeSpec() == Qt::UTC)
    {
        return QDateTime(due.date(), due.time(), QTimeZone::UTC);
    }
    if (previous.timeSpec() == Qt::TimeZone && previous.timeZone().isValid())
    {
        return QDateTime(due.date(), due.time(), previous.timeZone());
    }
    if (previous.timeSpec() == Qt::OffsetFromUTC)
    {
        return QDateTime(due.date(), due.time(), QTimeZone::fromSecondsAheadOfUtc(previous.offsetFromUtc()));
    }
    return QDateTime(due.date(), due.time());
}

} // namespace

EventFields defaultAppointment(const QDate &date, const QLocale &locale)
{
    const QDate appointmentDate = date.isValid() ? date : QDate::currentDate();
    const QTime now = QTime::currentTime();

    EventFields data;
    data.date = appointmentDate;
    data.startTime = now < QTime(23, 0) ? now : QTime(23, 0);
    data.endTime = now.addSecs(60 * 60);
    if (data.endTime <= data.startTime)
    {
        data.endTime = QTime(23, 59);
    }
    data.recurrenceRule.repeats = false;
    data.recurrenceRule.endDate = appointmentDate.addMonths(1);
    data.recurrenceRule.weekStart = static_cast<int>(locale.firstDayOfWeek());
    return data;
}

EventFields fromAppointmentOccurrence(const AppointmentOccurrence &appointment, const QLocale &locale)
{
    EventFields data;
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    if (!CalendarSnapshot::hasAppointmentSnapshot(appointment))
    {
        return data;
    }

    data.title = display.summary;
    data.location = display.location;
    data.description = display.description;
    data.url = display.url.toString();
    data.attachmentUri = display.attachmentUri;
    data.timeZoneId = display.timeZoneId;
    data.collectionId = appointment.ref.storage.collectionId;
    data.highlightMode = display.highlightMode;
    data.earlyWarningDays = display.earlyWarningDays;
    data.priority = display.priority;
    data.completed = display.completed;

    const bool recurrenceOccurrence = appointment.ref.recurrenceId.isValid() || display.hasRecurrenceId;
    const QDateTime start = recurrenceOccurrence && appointment.start.isValid() ? appointment.start : display.start;
    const QDateTime end = recurrenceOccurrence && appointment.end.isValid() ? appointment.end : display.end;
    data.date = start.date().isValid() ? start.date() : appointment.start.date();
    data.startTime = start.time().isValid() ? start.time() : appointment.start.time();
    data.endTime = end.time().isValid() ? end.time() : appointment.end.time();
    data.allDay = display.allDay;
    data.alarmMinutes = display.alarmMinutes;
    data.reminderMinutes = display.reminderMinutes;

    const QDate defaultEndDate = data.date.isValid() ? data.date.addMonths(1) : QDate::currentDate().addMonths(1);
    data.recurrenceRule =
        appointmentRecurrenceRule(appointment, defaultEndDate, static_cast<int>(locale.firstDayOfWeek()));
    if (recurrenceOccurrence)
    {
        data.recurrenceRule.repeats = false;
    }
    return data;
}

CalendarUtils::RecurrenceRule
appointmentRecurrenceRule(const AppointmentOccurrence &appointment, const QDate &defaultEndDate, int weekStart)
{
    CalendarUtils::RecurrenceRule rule = appointment.display.recurrenceRule;
    if (!rule.repeats)
    {
        rule.endDate = defaultEndDate.isValid() ? defaultEndDate : QDate::currentDate().addMonths(1);
        rule.weekStart = weekStart;
    }
    return rule;
}

KCalendarCore::Event::Ptr createEvent(const EventFields &data)
{
    KCalendarCore::Event::Ptr event = CalendarUtils::createEvent();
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
        data.recurrenceRule.endDate = dueDate.addMonths(1);
        data.recurrenceRule.weekStart = static_cast<int>(locale.firstDayOfWeek());
        return data;
    }

    data.title = todo->summary().trimmed();
    data.description = todo->description().trimmed();
    data.collectionId = task.storage.collectionId;
    data.highlightMode = CalendarUtils::highlightMode(todo.dynamicCast<KCalendarCore::Incidence>());
    data.earlyWarningDays = CalendarUtils::earlyWarningDays(todo.dynamicCast<KCalendarCore::Incidence>());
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
    data.recurrenceRule = CalendarUtils::recurrenceRule(
        todo.dynamicCast<KCalendarCore::Incidence>(), dueDate.addMonths(1), static_cast<int>(locale.firstDayOfWeek()));
    return data;
}

void applyToTodo(const KCalendarCore::Todo::Ptr &todo, const TaskFields &data)
{
    if (todo.isNull())
    {
        return;
    }

    todo->setSummary(data.title);
    todo->setDescription(data.description);
    CalendarUtils::setHighlightMode(todo.dynamicCast<KCalendarCore::Incidence>(), data.highlightMode);
    CalendarUtils::setEarlyWarningDays(todo.dynamicCast<KCalendarCore::Incidence>(), data.earlyWarningDays);
    QDateTime due;
    if (data.hasDue)
    {
        const QDateTime previousDue = todo->hasDueDate() ? todo->dtDue() : QDateTime();
        due = editedTaskDueDateTime(data.due, previousDue);
    }
    todo->setDtDue(due);
    CalendarUtils::setTodoRecurrenceRule(todo, data.recurrenceRule);
    todo->setCompleted(data.completed);
    todo->setPriority(data.priority);
    CalendarUtils::setRollForwardEnabled(todo, data.rollForward);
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
