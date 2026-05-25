#ifndef APPOINTMENTOCCURRENCES_H
#define APPOINTMENTOCCURRENCES_H

#include "calendarsnapshot.h"

#include <QDate>
#include <QDateTime>
#include <QList>

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>

namespace AppointmentOccurrences {

QList<AppointmentOccurrence> occurrenceSnapshots(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const StorageRef &storage,
                                                 const QString &uid,
                                                 const QDate &rangeStart,
                                                 const QDate &rangeEnd);
QDate displayEndDate(const AppointmentOccurrence &appointment);
bool overlapsDate(const AppointmentOccurrence &appointment, const QDate &date);
KCalendarCore::Event::Ptr editableSingleEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar);
bool canEditAsEvent(const KCalendarCore::MemoryCalendar::Ptr &calendar);

} // namespace AppointmentOccurrences

#endif // APPOINTMENTOCCURRENCES_H
