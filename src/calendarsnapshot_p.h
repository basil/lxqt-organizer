#ifndef CALENDARSNAPSHOT_P_H
#define CALENDARSNAPSHOT_P_H

#include "calendarsnapshot.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>
#include <KCalendarCore/Todo>

namespace CalendarSnapshot {

MutableEventPtr cloneEvent(const MutableEventPtr &event);
MutableEventPtr cloneEvent(const EventPtr &event);
MutableTodoPtr cloneTodo(const MutableTodoPtr &todo);
MutableTodoPtr cloneTodo(const TodoPtr &todo);
MutableCalendarPtr cloneCalendar(const MutableCalendarPtr &calendar);
MutableCalendarPtr cloneCalendar(const CalendarPtr &calendar);

} // namespace CalendarSnapshot

#endif // CALENDARSNAPSHOT_P_H
