#ifndef CALENDAROBJECTMUTATOR_H
#define CALENDAROBJECTMUTATOR_H

#include <QString>

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>
#include <KCalendarCore/Todo>

namespace CalendarObjectMutator {

bool hasIncidences(const KCalendarCore::MemoryCalendar::Ptr &calendar);
KCalendarCore::Event::Ptr editableEventForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid);
KCalendarCore::Todo::Ptr todoForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid);
bool replaceEventByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                       const QString &uid,
                       const KCalendarCore::Event::Ptr &replacement);
bool replaceSingleEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                        const KCalendarCore::Event::Ptr &replacement);
bool replaceTodoByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                      const QString &uid,
                      const KCalendarCore::Todo::Ptr &replacement);
bool replaceSingleTodo(const KCalendarCore::MemoryCalendar::Ptr &calendar, const KCalendarCore::Todo::Ptr &replacement);
bool removeEventsByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid);
bool removeTodoByUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid);

} // namespace CalendarObjectMutator

#endif // CALENDAROBJECTMUTATOR_H
