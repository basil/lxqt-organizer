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
    bool recurrence = true;
    bool attachment = true;
    bool alarms = true;
    bool dateTime = true;
    bool timeZone = true;
    bool summary = true;
    bool location = true;
    bool description = true;
    bool url = true;
    bool priority = true;
    bool highlightMode = true;
    bool earlyWarningDays = true;
    bool completed = true;
};

bool dateTimeFieldsChanged(const EventFields &patch, const QDateTime &start, const QDateTime &end, bool allDay);
void applyToEvent(const QSharedPointer<KCalendarCore::Event> &event, const EventFields &patch, Options options = {});

} // namespace EventPatcher

#endif // EVENTPATCHER_H
