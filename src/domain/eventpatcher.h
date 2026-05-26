#ifndef EVENTPATCHER_H
#define EVENTPATCHER_H

#include "calendareditordata.h"

#include <QDateTime>
#include <QSharedPointer>

namespace KCalendarCore {
class Event;
}

namespace EventPatcher {

struct Options
{
    bool attachment = true;
    bool dateTime = true;
    bool timeZone = true;
    bool summary = true;
    bool location = true;
    bool description = true;
    bool url = true;
    bool priority = true;
    bool highlightMode = true;
    bool completed = true;
    bool alarms = false;
    bool recurrence = false;
};

bool dateTimeFieldsChanged(const EventFields &patch, const QDateTime &start, const QDateTime &end, bool allDay);
Options changedOptionsForEvent(const QSharedPointer<KCalendarCore::Event> &event, const EventFields &patch);
bool hasChanges(const Options &options);
void applyToEvent(const QSharedPointer<KCalendarCore::Event> &event, const EventFields &patch, Options options = {});

} // namespace EventPatcher

#endif // EVENTPATCHER_H
