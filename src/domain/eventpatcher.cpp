#include "eventpatcher.h"

#include "eventdatetime.h"
#include "incidencefields.h"
#include "eventtimezone.h"

#include <QUrl>

#include <KCalendarCore/Event>
#include <KCalendarCore/Recurrence>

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

Options changedOptionsForEvent(const QSharedPointer<KCalendarCore::Event> &event, const EventFields &patch)
{
    Options options;
    options.attachment = false;
    options.dateTime = false;
    options.timeZone = false;
    options.summary = false;
    options.location = false;
    options.description = false;
    options.url = false;
    options.priority = false;
    options.highlightMode = false;
    options.completed = false;

    if (event.isNull())
    {
        return options;
    }

    options.summary = patch.title != event->summary().trimmed();
    options.location = patch.location != event->location().trimmed();
    options.description = patch.description != event->description();
    options.url = QUrl(patch.url.trimmed()) != event->url();
    options.attachment = patch.attachmentUri != CalendarUtils::attachmentUri(event).trimmed();
    options.dateTime = dateTimeFieldsChanged(patch, event->dtStart(), event->dtEnd(), event->allDay());
    options.timeZone = patch.timeZoneId != EventTimeZone::timeZoneId(event);
    options.highlightMode =
        patch.highlightMode != CalendarUtils::highlightMode(event.dynamicCast<KCalendarCore::Incidence>());
    options.priority = patch.priority != event->priority();
    options.completed = patch.completed != CalendarUtils::isEventCompleted(event);
    return options;
}

bool hasChanges(const Options &options)
{
    return options.attachment || options.dateTime || options.timeZone || options.summary || options.location ||
           options.description || options.url || options.priority || options.highlightMode || options.completed ||
           options.alarms || options.recurrence;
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
        EventTimeZone::setTimeZoneId(event, patch.timeZoneId);
    }
    if (options.dateTime)
    {
        EventDateTime::setFullDay(event, patch.allDay ? 1 : 0);
        EventDateTime::setDate(event, patch.date);
        EventDateTime::setStartTime(event, patch.startTime);
        EventDateTime::setEndTime(event, patch.endTime);
    }
    if (options.timeZone && !applyTimeZoneBeforeDateTime)
    {
        EventTimeZone::setTimeZoneId(event, patch.timeZoneId);
    }
    if (options.highlightMode)
    {
        CalendarUtils::setHighlightMode(event.dynamicCast<KCalendarCore::Incidence>(), patch.highlightMode);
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
        event->clearAlarms();
    }
    if (options.recurrence && event->recurrence())
    {
        event->recurrence()->unsetRecurs();
    }
}

} // namespace EventPatcher
