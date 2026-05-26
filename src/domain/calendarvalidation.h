#ifndef CALENDARVALIDATION_H
#define CALENDARVALIDATION_H

#include <QString>

#include <KCalendarCore/MemoryCalendar>

namespace CalendarValidation {

bool isSupportedCalendar(const KCalendarCore::MemoryCalendar::Ptr &calendar);
QString calendarUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &fallback);

} // namespace CalendarValidation

#endif // CALENDARVALIDATION_H
