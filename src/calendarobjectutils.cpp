#include "calendarobjectutils.h"

#include <QHash>
#include <QSet>

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>

namespace {

struct EventUidState
{
    bool hasMaster = false;
    bool masterRecurs = false;
    QSet<QString> recurrenceIds;
};

} // namespace

namespace CalendarObjectUtils {

bool isSupportedCalendar(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (calendar.isNull())
    {
        return false;
    }
    if (!calendar->journals().isEmpty())
    {
        return false;
    }

    const KCalendarCore::Event::List events = calendar->events();
    const KCalendarCore::Todo::List todos = calendar->rawTodos();
    if (events.isEmpty() && todos.isEmpty())
    {
        return false;
    }

    for (const KCalendarCore::Todo::Ptr &todo : todos)
    {
        if (todo.isNull() || todo->uid().isEmpty())
        {
            return false;
        }
    }

    QHash<QString, EventUidState> eventStates;
    for (const KCalendarCore::Event::Ptr &event : events)
    {
        if (event.isNull())
        {
            return false;
        }
        const QString uid = event->uid();
        if (uid.isEmpty())
        {
            return false;
        }

        EventUidState &state = eventStates[uid];
        if (!event->hasRecurrenceId())
        {
            if (state.hasMaster)
            {
                return false;
            }
            state.hasMaster = true;
            state.masterRecurs = event->recurs();
            continue;
        }

        const QString recurrenceId = event->recurrenceId().toString(Qt::ISODateWithMs);
        if (recurrenceId.isEmpty() || state.recurrenceIds.contains(recurrenceId))
        {
            return false;
        }
        state.recurrenceIds.insert(recurrenceId);
    }

    for (auto it = eventStates.cbegin(); it != eventStates.cend(); ++it)
    {
        const EventUidState &state = it.value();
        if (!state.hasMaster || (!state.recurrenceIds.isEmpty() && !state.masterRecurs))
        {
            return false;
        }
    }

    return true;
}

QString calendarUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &fallback)
{
    if (calendar.isNull())
    {
        return fallback;
    }

    const KCalendarCore::Event::List events = calendar->events();
    if (!events.isEmpty() && !events.constFirst().isNull() && !events.constFirst()->uid().isEmpty())
    {
        return events.constFirst()->uid();
    }
    const KCalendarCore::Todo::List todos = calendar->rawTodos();
    if (!todos.isEmpty() && !todos.constFirst().isNull() && !todos.constFirst()->uid().isEmpty())
    {
        return todos.constFirst()->uid();
    }
    return fallback;
}

} // namespace CalendarObjectUtils
