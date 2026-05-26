#include "calendarobjectmutator.h"

namespace CalendarObjectMutator {

bool hasIncidences(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    return !calendar.isNull() && (!calendar->events().isEmpty() || !calendar->rawTodos().isEmpty());
}

KCalendarCore::Event::Ptr editableEventForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return {};
    }

    KCalendarCore::Event::Ptr matched;
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (event.isNull() || event->uid() != uid)
        {
            continue;
        }
        if (event->hasRecurrenceId() || !matched.isNull())
        {
            return {};
        }
        matched = event;
    }
    return matched;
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

bool replaceEventByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                       const QString &uid,
                       const KCalendarCore::Event::Ptr &replacement)
{
    const KCalendarCore::Event::Ptr storedEvent = editableEventForUid(calendar, uid);
    return !storedEvent.isNull() && !replacement.isNull() && calendar->deleteEvent(storedEvent) &&
           calendar->addEvent(replacement);
}

bool replaceSingleEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                        const KCalendarCore::Event::Ptr &replacement)
{
    if (calendar.isNull() || replacement.isNull())
    {
        return false;
    }
    const KCalendarCore::Event::List events = calendar->events();
    return events.size() == 1 && !events.constFirst().isNull() && calendar->deleteEvent(events.constFirst()) &&
           calendar->addEvent(replacement);
}

bool replaceTodoByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                      const QString &uid,
                      const KCalendarCore::Todo::Ptr &replacement)
{
    const KCalendarCore::Todo::Ptr storedTodo = todoForUid(calendar, uid);
    return !storedTodo.isNull() && !replacement.isNull() && calendar->deleteTodo(storedTodo) &&
           calendar->addTodo(replacement);
}

bool replaceSingleTodo(const KCalendarCore::MemoryCalendar::Ptr &calendar, const KCalendarCore::Todo::Ptr &replacement)
{
    if (calendar.isNull() || replacement.isNull())
    {
        return false;
    }
    const KCalendarCore::Todo::List todos = calendar->rawTodos();
    return todos.size() == 1 && !todos.constFirst().isNull() && calendar->deleteTodo(todos.constFirst()) &&
           calendar->addTodo(replacement);
}

bool removeEventsByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return false;
    }

    bool removed = false;
    const KCalendarCore::Event::List events = calendar->events();
    for (const KCalendarCore::Event::Ptr &event : events)
    {
        if (!event.isNull() && event->uid() == uid)
        {
            removed = calendar->deleteEvent(event) || removed;
        }
    }
    return removed;
}

bool removeTodoByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    const KCalendarCore::Todo::Ptr todo = todoForUid(calendar, uid);
    return !todo.isNull() && calendar->deleteTodo(todo);
}

} // namespace CalendarObjectMutator
