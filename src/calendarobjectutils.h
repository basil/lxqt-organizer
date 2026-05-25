#ifndef CALENDAROBJECTUTILS_H
#define CALENDAROBJECTUTILS_H

#include <QString>

#include <KCalendarCore/MemoryCalendar>

namespace CalendarObjectUtils {

bool isSupportedCalendar(const KCalendarCore::MemoryCalendar::Ptr &calendar);
QString calendarUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &fallback);

} // namespace CalendarObjectUtils

#endif // CALENDAROBJECTUTILS_H
