#include "icalcodec.h"

#include <QTimeZone>

#include <KCalendarCore/ICalFormat>

namespace {

KCalendarCore::MemoryCalendar::Ptr newCalendar()
{
    return KCalendarCore::MemoryCalendar::Ptr(new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));
}

} // namespace

namespace ICalCodec {

KCalendarCore::MemoryCalendar::Ptr parse(const QString &text)
{
    if (text.trimmed().isEmpty())
    {
        return {};
    }

    KCalendarCore::MemoryCalendar::Ptr calendar = newCalendar();
    KCalendarCore::ICalFormat format;
    return format.fromRawString(calendar, text.toUtf8()) ? calendar : KCalendarCore::MemoryCalendar::Ptr();
}

QString serialize(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (calendar.isNull())
    {
        return QString();
    }

    KCalendarCore::ICalFormat format;
    const QString text = format.toString(calendar);
    return text.isEmpty() ? QString() : text;
}

} // namespace ICalCodec
