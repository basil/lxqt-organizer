#include "calendarvalidation.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>

namespace CalendarValidation {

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

} // namespace CalendarValidation
