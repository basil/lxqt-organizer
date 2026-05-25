#include "eventpatcher.h"

#include "calendarutils.h"

#include <QUrl>

#include <KCalendarCore/Event>

namespace EventPatcher {

bool dateTimeFieldsChanged(const EventFields &patch, const QDateTime &start, const QDateTime &end, bool allDay)
{
    const QDateTime effectiveEnd = end.isValid() ? end : start;
    if (patch.allDay != allDay)
    {
        return true;
    }
    if (patch.date != start.date())
    {
        return true;
    }
    if (!allDay && patch.startTime != start.time())
    {
        return true;
    }
    return !allDay && patch.endTime != effectiveEnd.time();
}

void applyToEvent(const QSharedPointer<KCalendarCore::Event> &event, const EventFields &patch, Options options)
{
    if (event.isNull())
    {
        return;
    }

    if (options.summary)
    {
        event->setSummary(patch.title);
    }
    if (options.location)
    {
        event->setLocation(patch.location);
    }
    if (options.description)
    {
        event->setDescription(patch.description);
    }
    if (options.url)
    {
        CalendarUtils::setUrl(event, QUrl(patch.url.trimmed()));
    }
    if (options.attachment)
    {
        CalendarUtils::setAttachmentUri(event, patch.attachmentUri);
    }
    const bool applyTimeZoneBeforeDateTime =
        options.dateTime && options.timeZone &&
        dateTimeFieldsChanged(patch, event->dtStart(), event->dtEnd(), event->allDay());
    if (applyTimeZoneBeforeDateTime)
    {
        CalendarUtils::setTimeZoneId(event, patch.timeZoneId);
    }
    if (options.dateTime)
    {
        CalendarUtils::setFullDay(event, patch.allDay ? 1 : 0);
        CalendarUtils::setDate(event, patch.date);
        CalendarUtils::setStartTime(event, patch.startTime);
        CalendarUtils::setEndTime(event, patch.endTime);
    }
    if (options.timeZone && !applyTimeZoneBeforeDateTime)
    {
        CalendarUtils::setTimeZoneId(event, patch.timeZoneId);
    }
    if (options.highlightMode)
    {
        CalendarUtils::setHighlightMode(event.dynamicCast<KCalendarCore::Incidence>(), patch.highlightMode);
    }
    if (options.earlyWarningDays)
    {
        CalendarUtils::setEarlyWarningDays(event.dynamicCast<KCalendarCore::Incidence>(), patch.earlyWarningDays);
    }
    if (options.priority)
    {
        event->setPriority(patch.priority);
    }
    if (options.completed)
    {
        CalendarUtils::setEventCompleted(event, patch.completed);
    }
    if (options.alarms)
    {
        CalendarUtils::setAlarmMinutes(event, patch.alarmMinutes);
    }
    if (options.recurrence)
    {
        CalendarUtils::setEventRecurrenceRule(event, patch.recurrenceRule);
    }
}

} // namespace EventPatcher
