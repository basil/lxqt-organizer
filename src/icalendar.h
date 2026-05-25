#ifndef ICALENDAR_H
#define ICALENDAR_H

#include <QString>

#include <KCalendarCore/MemoryCalendar>

namespace ICalendar {

struct Codec
{};

KCalendarCore::MemoryCalendar::Ptr parse(const QString &text);
QString serialize(const KCalendarCore::MemoryCalendar::Ptr &calendar);

} // namespace ICalendar

#endif // ICALENDAR_H
