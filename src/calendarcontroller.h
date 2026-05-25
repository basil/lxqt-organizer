#ifndef CALENDARCONTROLLER_H
#define CALENDARCONTROLLER_H

#include "appointmentreader.h"
#include "appointmentservice.h"
#include "collectionservice.h"

class CalendarController
{
public:
    CalendarController(const CollectionService &collections,
                       const AppointmentReader &reader,
                       const AppointmentService &appointments);

    const CollectionService &collections() const;
    const AppointmentReader &reader() const;
    const AppointmentService &appointments() const;
    EventFields defaultAppointmentEditorData(const QDate &date, const QLocale &locale) const;
    EventFields editorDataForOccurrence(const AppointmentOccurrence &appointment, const QLocale &locale) const;
    // Async methods return worker-thread work; callers must use QFutureWatcher
    // or another queued UI-thread handoff before touching widgets.
    QFuture<StorageStatus> addAppointmentAsync(const EventFields &appointment) const;
    QFuture<StorageStatus> updateAppointmentSeriesAsync(const AppointmentOccurrence &currentOccurrence,
                                                        const EventFields &appointment) const;
    QFuture<StorageStatus> updateAppointmentOccurrenceAsync(const AppointmentOccurrence &currentOccurrence,
                                                            const EventFields &appointment) const;
    QFuture<AppointmentSaveResult> saveAppointmentAsync(const AppointmentOccurrence &currentOccurrence,
                                                        const EventFields &appointment,
                                                        const QString &destinationCollectionId) const;
    QFuture<StorageStatus> deleteAppointmentAsync(const OccurrenceRef &occurrence) const;
    QFuture<StorageStatus> deleteAppointmentOccurrenceAsync(const AppointmentOccurrence &occurrence) const;
    QFuture<ImportResult> addImportedAppointmentsAsync(const QList<AppointmentImportData> &appointments,
                                                       const QString &collectionId) const;

private:
    const CollectionService &m_collections;
    const AppointmentReader &m_reader;
    const AppointmentService &m_appointments;
};

#endif // CALENDARCONTROLLER_H
