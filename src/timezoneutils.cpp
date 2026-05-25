#include "calendarutils.h"

#include <QDate>
#include <QDateTime>
#include <QTime>
#include <QTimeZone>

namespace CalendarUtils {

QString timeZoneId(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull() || !event->dtStart().isValid())
    {
        return QString::fromUtf8(QTimeZone::systemTimeZoneId());
    }

    const QTimeZone zone = event->dtStart().timeZone();
    return zone.isValid() ? QString::fromUtf8(zone.id()) : QString::fromUtf8(QTimeZone::systemTimeZoneId());
}

void setTimeZoneId(const KCalendarCore::Event::Ptr &event, const QString &timeZoneId)
{
    if (event.isNull())
    {
        return;
    }

    QTimeZone zone(timeZoneId.trimmed().toUtf8());
    if (!zone.isValid())
    {
        zone = QTimeZone::systemTimeZone();
    }

    const QDateTime oldStart = event->dtStart();
    const QDateTime oldEnd = event->dtEnd().isValid() ? event->dtEnd() : event->dtStart();

    if (event->allDay())
    {
        const QDate startDate = oldStart.date().isValid() ? oldStart.date() : QDate::currentDate();
        const QDate endDate = oldEnd.date().isValid() ? oldEnd.date() : startDate;
        event->setDtStart(QDateTime(startDate, QTime(0, 0), zone));
        event->setDtEnd(QDateTime(endDate, QTime(0, 0), zone));
        return;
    }

    if (oldStart.isValid())
    {
        event->setDtStart(oldStart.toTimeZone(zone));
        event->setDtEnd(oldEnd.isValid() ? oldEnd.toTimeZone(zone) : event->dtStart());
        return;
    }

    const QDate startDate = QDate::currentDate();
    event->setDtStart(QDateTime(startDate, QTime(0, 0), zone));
    event->setDtEnd(event->dtStart());
}

} // namespace CalendarUtils
