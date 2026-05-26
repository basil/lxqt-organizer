#include "todopatcher.h"

#include "eventdatetime.h"
#include "incidencefields.h"

#include <QDateTime>
#include <QTimeZone>

#include <KCalendarCore/Recurrence>
#include <KCalendarCore/Todo>

namespace TodoPatcher {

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

Options changedOptionsForTodo(const QSharedPointer<KCalendarCore::Todo> &todo, const TaskFields &patch)
{
    Options options;
    options.due = false;
    options.summary = false;
    options.description = false;
    options.priority = false;
    options.highlightMode = false;
    options.completed = false;
    options.rollForward = false;
    options.recurrence = false;

    if (todo.isNull())
    {
        return options;
    }

    const bool hadDue = todo->hasDueDate();
    QDateTime due;
    if (patch.hasDue)
    {
        const QDateTime previousDue = hadDue ? todo->dtDue() : QDateTime();
        due = editedTaskDueDateTime(patch.due, previousDue);
    }

    options.summary = patch.title != todo->summary().trimmed();
    options.description = patch.description != todo->description().trimmed();
    options.highlightMode =
        patch.highlightMode != CalendarUtils::highlightMode(todo.dynamicCast<KCalendarCore::Incidence>());
    options.due = patch.hasDue != hadDue || (patch.hasDue && due != todo->dtDue());
    options.completed = patch.completed != todo->isCompleted();
    options.priority = patch.priority != todo->priority();
    options.rollForward = patch.rollForward != CalendarUtils::isRollForwardEnabled(todo);
    return options;
}

bool hasChanges(const Options &options)
{
    return options.due || options.summary || options.description || options.priority || options.highlightMode ||
           options.completed || options.rollForward || options.recurrence;
}

void applyToTodo(const QSharedPointer<KCalendarCore::Todo> &todo, const TaskFields &patch, Options options)
{
    if (todo.isNull())
    {
        return;
    }

    if (options.summary)
    {
        todo->setSummary(patch.title);
    }
    if (options.description)
    {
        todo->setDescription(patch.description);
    }
    if (options.highlightMode)
    {
        CalendarUtils::setHighlightMode(todo.dynamicCast<KCalendarCore::Incidence>(), patch.highlightMode);
    }

    QDateTime due;
    const bool hadDue = todo->hasDueDate();
    if (patch.hasDue)
    {
        const QDateTime previousDue = hadDue ? todo->dtDue() : QDateTime();
        due = editedTaskDueDateTime(patch.due, previousDue);
    }
    if (options.due)
    {
        todo->setDtDue(due);
    }

    if (options.completed)
    {
        todo->setCompleted(patch.completed);
    }
    if (options.priority)
    {
        todo->setPriority(patch.priority);
    }
    if (options.rollForward)
    {
        CalendarUtils::setRollForwardEnabled(todo, patch.rollForward);
    }
    if (options.recurrence && todo->recurrence())
    {
        todo->recurrence()->unsetRecurs();
    }
}

} // namespace TodoPatcher
