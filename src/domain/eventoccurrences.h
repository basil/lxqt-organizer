#ifndef EVENTOCCURRENCES_H
#define EVENTOCCURRENCES_H

#include "calendarsnapshot.h"

#include <QDate>
#include <QDateTime>
#include <QList>

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>

namespace EventOccurrences {

QList<EventOccurrence> occurrenceSnapshots(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const StorageRef &storage,
                                                 const QString &uid,
                                                 const QDate &rangeStart,
                                                 const QDate &rangeEnd);
QDate displayEndDate(const EventOccurrence &event);
bool overlapsDate(const EventOccurrence &event, const QDate &date);
KCalendarCore::Event::Ptr editableSingleEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar);
bool canEditAsEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar);

} // namespace EventOccurrences

#endif // EVENTOCCURRENCES_H
