#include "appointmentoccurrences.h"

#include <QSet>
#include <QTimeZone>

#include <KCalendarCore/OccurrenceIterator>

namespace {

QTimeZone calendarTimeZone(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (!calendar.isNull() && calendar->timeZone().isValid())
    {
        return calendar->timeZone();
    }
    return QTimeZone::systemTimeZone();
}

QDateTime endOfDate(const QDate &date, const QTimeZone &timeZone)
{
    return QDateTime(date, QTime(23, 59, 59, 999), timeZone);
}

QDateTime displayDateTime(const QDateTime &dateTime, const QTimeZone &displayTimeZone)
{
    if (!dateTime.isValid())
    {
        return {};
    }
    if (dateTime.timeSpec() == Qt::UTC || dateTime.timeSpec() == Qt::TimeZone)
    {
        return dateTime.toTimeZone(displayTimeZone);
    }
    return dateTime;
}

AppointmentOccurrence occurrenceFromEvent(const KCalendarCore::Event::Ptr &event,
                                          const StorageRef &storage,
                                          const QString &fallbackUid,
                                          const QDateTime &start,
                                          const QDateTime &end,
                                          const QDateTime &recurrenceId,
                                          const QTimeZone &displayTimeZone)
{
    AppointmentOccurrence appointment;
    appointment.ref.storage = storage;
    appointment.ref.uid = event->uid().isEmpty() ? fallbackUid : event->uid();
    appointment.ref.recurrenceId = recurrenceId;
    appointment.start = displayDateTime(start, displayTimeZone);
    appointment.end = displayDateTime(end.isValid() ? end : start, displayTimeZone);
    appointment.display =
        CalendarSnapshot::appointmentDisplaySnapshotFromEvent(event, {}, appointment.start, appointment.end);
    return appointment;
}

QDate occurrenceDisplayEndDate(const AppointmentOccurrence &appointment)
{
    if (!appointment.end.isValid())
    {
        return appointment.start.date();
    }
    if (appointment.end.date() > appointment.start.date() && appointment.end.time() == QTime(0, 0))
    {
        return appointment.end.date().addDays(-1);
    }
    return appointment.end.date();
}

bool occurrenceOverlapsRange(const AppointmentOccurrence &occurrence, const QDate &rangeStart, const QDate &rangeEnd)
{
    if (!rangeStart.isValid() && !rangeEnd.isValid())
    {
        return true;
    }
    if (!occurrence.start.date().isValid())
    {
        return false;
    }

    const QDate occurrenceEnd =
        occurrenceDisplayEndDate(occurrence).isValid() ? occurrenceDisplayEndDate(occurrence) : occurrence.start.date();
    if (rangeStart.isValid() && occurrenceEnd < rangeStart)
    {
        return false;
    }
    if (rangeEnd.isValid() && occurrence.start.date() > rangeEnd)
    {
        return false;
    }
    return true;
}

bool hasEditableAppointmentTimes(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull())
    {
        return false;
    }
    if (event->allDay())
    {
        return true;
    }
    const QDateTime start = event->dtStart();
    const QDateTime end = event->dtEnd();
    return start.isValid() && end.isValid();
}

bool canEditEventAsAppointment(const KCalendarCore::Event::Ptr &event)
{
    return !event.isNull() && !event->hasRecurrenceId() && hasEditableAppointmentTimes(event);
}

QList<AppointmentOccurrence> expandedOccurrences(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const StorageRef &storage,
                                                 const QString &uid,
                                                 const QDate &rangeStart,
                                                 const QDate &rangeEnd)
{
    QList<AppointmentOccurrence> results;
    if (calendar.isNull() || !rangeStart.isValid() || !rangeEnd.isValid() || rangeEnd < rangeStart)
    {
        return results;
    }

    const QTimeZone displayTimeZone = calendarTimeZone(calendar);
    const QDateTime start(rangeStart, QTime(0, 0), displayTimeZone);
    const QDateTime end = rangeEnd == QDate(9999, 12, 31)
                              ? endOfDate(rangeEnd, displayTimeZone)
                              : QDateTime(rangeEnd.addDays(1), QTime(0, 0), displayTimeZone);

    KCalendarCore::OccurrenceIterator iterator(*calendar, start, end);
    while (iterator.hasNext())
    {
        iterator.next();
        const KCalendarCore::Event::Ptr event = iterator.incidence().dynamicCast<KCalendarCore::Event>();
        if (event.isNull())
        {
            continue;
        }
        const AppointmentOccurrence occurrence = occurrenceFromEvent(event,
                                                                     storage,
                                                                     uid,
                                                                     iterator.occurrenceStartDate(),
                                                                     iterator.occurrenceEndDate(),
                                                                     iterator.recurrenceId(),
                                                                     displayTimeZone);
        if (occurrenceOverlapsRange(occurrence, rangeStart, rangeEnd))
        {
            results.append(occurrence);
        }
    }
    return results;
}

} // namespace

namespace AppointmentOccurrences {

QDate displayEndDate(const AppointmentOccurrence &appointment)
{
    if (!appointment.end.isValid())
    {
        return appointment.start.date();
    }
    if (appointment.end.date() > appointment.start.date() && appointment.end.time() == QTime(0, 0))
    {
        return appointment.end.date().addDays(-1);
    }
    return appointment.end.date();
}

bool overlapsDate(const AppointmentOccurrence &appointment, const QDate &date)
{
    if (!date.isValid() || !appointment.start.date().isValid())
    {
        return false;
    }

    const QDate lastDate = displayEndDate(appointment);
    return appointment.start.date() <= date && (!lastDate.isValid() || lastDate >= date);
}

QList<AppointmentOccurrence> occurrenceSnapshots(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const StorageRef &storage,
                                                 const QString &uid,
                                                 const QDate &rangeStart,
                                                 const QDate &rangeEnd)
{
    return expandedOccurrences(calendar, storage, uid, rangeStart, rangeEnd);
}

KCalendarCore::Event::Ptr editableSingleEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (calendar.isNull())
    {
        return {};
    }

    const KCalendarCore::Event::List events = calendar->events();
    if (events.size() != 1 || !canEditEventAsAppointment(events.constFirst()))
    {
        return {};
    }
    return events.constFirst();
}

bool canEditAsEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    return !editableSingleEvent(calendar).isNull();
}

} // namespace AppointmentOccurrences
