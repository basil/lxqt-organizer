#ifndef CALENDAREDITORMAPPER_H
#define CALENDAREDITORMAPPER_H

#include "calendareditordata.h"
#include "calendarsnapshot.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>

#include <QDate>
#include <QLocale>

namespace CalendarEditorMapper {

EventFields defaultEvent(const QDate &date, const QLocale &locale);
EventFields fromEventOccurrence(const EventOccurrence &event, const QLocale &locale);
KCalendarCore::Event::Ptr createEvent(const EventFields &data);

TaskFields fromTaskSnapshot(const TaskSnapshot &task, const QDate &defaultDueDate, const QLocale &locale);
KCalendarCore::Todo::Ptr createTodo(const TaskFields &data);
void applyToTodo(const KCalendarCore::Todo::Ptr &todo, const TaskFields &data);
void applyToTaskSnapshot(TaskSnapshot *task, const TaskFields &data);

} // namespace CalendarEditorMapper

#endif // CALENDAREDITORMAPPER_H
