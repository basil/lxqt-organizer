#ifndef RECURRENCESERVICE_H
#define RECURRENCESERVICE_H

#include "appointmentcommands.h"
#include "calendarsnapshot.h"
#include "calendarutils.h"
#include "eventpatcher.h"
#include "storageoperationresult.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QTime>

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>

class RecurrenceService
{
public:
    struct CalendarResult
    {
        StorageStatus status = StorageStatus::IoError;
        KCalendarCore::MemoryCalendar::Ptr calendar;

        bool isOk() const { return status == StorageStatus::Ok && !calendar.isNull(); }
    };

    static KCalendarCore::Event::Ptr masterEventForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                       const QString &uid);
    static CalendarResult updateSeries(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                       const QString &uid,
                                       const AppointmentOccurrence &currentOccurrence,
                                       const EventFields &patch);
    static StorageResult<CalendarObject>
    updateSeries(CalendarObject object, const AppointmentOccurrence &currentOccurrence, const EventFields &patch);
    static CalendarResult updateOccurrence(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                           const QString &uid,
                                           const AppointmentOccurrence &currentOccurrence,
                                           const EventFields &patch);
    static StorageResult<CalendarObject>
    updateOccurrence(CalendarObject object, const AppointmentOccurrence &currentOccurrence, const EventFields &patch);
    static CalendarResult deleteOccurrence(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                           const QString &uid,
                                           const OccurrenceRef &occurrence);
    static StorageResult<CalendarObject> deleteOccurrence(CalendarObject object, const OccurrenceRef &occurrence);

    static QDateTime recurrenceIdForOccurrence(const AppointmentOccurrence &occurrence);
    static KCalendarCore::Event::Ptr exceptionEventForRecurrenceId(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                                   const QString &uid,
                                                                   const QDateTime &recurrenceId);
    static void removeExceptionEventForRecurrenceId(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                    const QString &uid,
                                                    const QDateTime &recurrenceId);
    static void removeExceptionEventsForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid);
    static bool hasExceptionStateForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                        const QString &uid,
                                        const KCalendarCore::Event::Ptr &master);
    static bool moveThisAndFutureExceptionPastDeletedAnchor(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                            const KCalendarCore::Event::Ptr &master,
                                                            const KCalendarCore::Event::Ptr &exception,
                                                            const QDateTime &recurrenceId);

private:
    static void applyPatchToEvent(const KCalendarCore::Event::Ptr &event,
                                  const EventFields &patch,
                                  EventPatcher::Options options = {});
    static bool
    dateTimeFieldsChanged(const EventFields &patch, const QDateTime &start, const QDateTime &end, bool allDay);
    static StorageStatus updateSeriesInPlace(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                             const QString &uid,
                                             const AppointmentOccurrence &currentOccurrence,
                                             const EventFields &patch);
    static StorageStatus updateOccurrenceInPlace(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const QString &uid,
                                                 const AppointmentOccurrence &currentOccurrence,
                                                 const EventFields &patch);
    static StorageStatus deleteOccurrenceInPlace(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                 const QString &uid,
                                                 const OccurrenceRef &occurrence);
};

namespace RecurrenceUtils {

bool sameRecurrenceId(const QDateTime &left, const QDateTime &right);
QDateTime shiftedByRecurrenceIdDelta(const QDateTime &dateTime,
                                     const QDateTime &fromRecurrenceId,
                                     const QDateTime &toRecurrenceId,
                                     bool allDay);
QDateTime eventDateTimeFromDisplay(const QDate &date,
                                   const QTime &time,
                                   const QDateTime &displayReference,
                                   const QDateTime &eventReference);

} // namespace RecurrenceUtils

#endif // RECURRENCESERVICE_H
