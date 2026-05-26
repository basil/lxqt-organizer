#ifndef ICALCODEC_H
#define ICALCODEC_H

#include <QString>

#include <KCalendarCore/MemoryCalendar>

namespace ICalCodec {

struct Codec
{};

KCalendarCore::MemoryCalendar::Ptr parse(const QString &text);
QString serialize(const KCalendarCore::MemoryCalendar::Ptr &calendar);

} // namespace ICalCodec

#endif // ICALCODEC_H
