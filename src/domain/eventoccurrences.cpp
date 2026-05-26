#include "eventoccurrences.h"

#include <QTimeZone>

namespace {

QTimeZone calendarTimeZone(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (!calendar.isNull() && calendar->timeZone().isValid())
    {
        return calendar->timeZone();
    }
    return QTimeZone::systemTimeZone();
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

EventOccurrence occurrenceFromEvent(const KCalendarCore::Event::Ptr &event,
                                    const StorageRef &storage,
                                    const QString &fallbackUid,
                                    const QDateTime &start,
                                    const QDateTime &end,
                                    const QTimeZone &displayTimeZone)
{
    EventOccurrence occurrence;
    occurrence.ref.storage = storage;
    occurrence.ref.uid = event->uid().isEmpty() ? fallbackUid : event->uid();
    occurrence.start = displayDateTime(start, displayTimeZone);
    occurrence.end = displayDateTime(end.isValid() ? end : start, displayTimeZone);
    occurrence.display =
        CalendarSnapshot::eventDisplaySnapshotFromEvent(event, {}, occurrence.start, occurrence.end);
    return occurrence;
}

QDate occurrenceDisplayEndDate(const EventOccurrence &event)
{
    if (!event.end.isValid())
    {
        return event.start.date();
    }
    if (event.end.date() > event.start.date() && event.end.time() == QTime(0, 0))
    {
        return event.end.date().addDays(-1);
    }
    return event.end.date();
}

bool occurrenceOverlapsRange(const EventOccurrence &occurrence, const QDate &rangeStart, const QDate &rangeEnd)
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

bool hasEditableEventTimes(const KCalendarCore::Event::Ptr &event)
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

QList<EventOccurrence> eventSnapshots(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                            const StorageRef &storage,
                                            const QString &uid,
                                            const QDate &rangeStart,
                                            const QDate &rangeEnd)
{
    QList<EventOccurrence> results;
    if (calendar.isNull() || !rangeStart.isValid() || !rangeEnd.isValid() || rangeEnd < rangeStart)
    {
        return results;
    }

    const QTimeZone displayTimeZone = calendarTimeZone(calendar);
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (event.isNull() || event->hasRecurrenceId() || !hasEditableEventTimes(event))
        {
            continue;
        }
        const EventOccurrence occurrence =
            occurrenceFromEvent(event,
                                storage,
                                uid,
                                event->dtStart(),
                                event->dtEnd().isValid() ? event->dtEnd() : event->dtStart(),
                                displayTimeZone);
        if (occurrenceOverlapsRange(occurrence, rangeStart, rangeEnd))
        {
            results.append(occurrence);
        }
    }
    return results;
}

} // namespace

namespace EventOccurrences {

QDate displayEndDate(const EventOccurrence &event)
{
    if (!event.end.isValid())
    {
        return event.start.date();
    }
    if (event.end.date() > event.start.date() && event.end.time() == QTime(0, 0))
    {
        return event.end.date().addDays(-1);
    }
    return event.end.date();
}

bool overlapsDate(const EventOccurrence &event, const QDate &date)
{
    if (!date.isValid() || !event.start.date().isValid())
    {
        return false;
    }

    const QDate lastDate = displayEndDate(event);
    return event.start.date() <= date && (!lastDate.isValid() || lastDate >= date);
}

QList<EventOccurrence> occurrenceSnapshots(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const StorageRef &storage,
                                                 const QString &uid,
                                                 const QDate &rangeStart,
                                                 const QDate &rangeEnd)
{
    return eventSnapshots(calendar, storage, uid, rangeStart, rangeEnd);
}

KCalendarCore::Event::Ptr editableSingleEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (calendar.isNull())
    {
        return {};
    }

    const KCalendarCore::Event::List events = calendar->events();
    if (events.size() != 1 || !hasEditableEventTimes(events.constFirst()))
    {
        return {};
    }
    return events.constFirst();
}

bool canEditAsEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    return !editableSingleEvent(calendar).isNull();
}

} // namespace EventOccurrences
