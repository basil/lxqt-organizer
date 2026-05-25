#include "calendarcontroller.h"

CalendarController::CalendarController(const CollectionService &collections,
                                       const AppointmentReader &reader,
                                       const AppointmentService &appointments)
    : m_collections(collections)
    , m_reader(reader)
    , m_appointments(appointments)
{}

const CollectionService &CalendarController::collections() const
{
    return m_collections;
}

const AppointmentReader &CalendarController::reader() const
{
    return m_reader;
}

const AppointmentService &CalendarController::appointments() const
{
    return m_appointments;
}

EventFields CalendarController::defaultAppointmentEditorData(const QDate &date, const QLocale &locale) const
{
    return m_reader.defaultAppointmentEditorData(date, locale);
}

EventFields CalendarController::editorDataForOccurrence(const AppointmentOccurrence &appointment,
                                                        const QLocale &locale) const
{
    return m_reader.editorDataForOccurrence(appointment, locale);
}

QFuture<StorageStatus> CalendarController::addAppointmentAsync(const EventFields &appointment) const
{
    return m_appointments.addAppointmentAsync(appointment);
}

QFuture<StorageStatus> CalendarController::updateAppointmentSeriesAsync(const AppointmentOccurrence &currentOccurrence,
                                                                        const EventFields &appointment) const
{
    return m_appointments.updateAppointmentSeriesAsync(currentOccurrence, appointment);
}

QFuture<StorageStatus>
CalendarController::updateAppointmentOccurrenceAsync(const AppointmentOccurrence &currentOccurrence,
                                                     const EventFields &appointment) const
{
    return m_appointments.updateAppointmentOccurrenceAsync(currentOccurrence, appointment);
}

QFuture<AppointmentSaveResult> CalendarController::saveAppointmentAsync(const AppointmentOccurrence &currentOccurrence,
                                                                        const EventFields &appointment,
                                                                        const QString &destinationCollectionId) const
{
    return m_appointments.saveAppointmentAsync(currentOccurrence, appointment, destinationCollectionId);
}

QFuture<StorageStatus> CalendarController::deleteAppointmentAsync(const OccurrenceRef &occurrence) const
{
    return m_appointments.deleteAppointmentAsync(occurrence);
}

QFuture<StorageStatus>
CalendarController::deleteAppointmentOccurrenceAsync(const AppointmentOccurrence &occurrence) const
{
    return m_appointments.deleteAppointmentOccurrenceAsync(occurrence);
}

QFuture<ImportResult> CalendarController::addImportedAppointmentsAsync(const QList<AppointmentImportData> &appointments,
                                                                       const QString &collectionId) const
{
    return m_appointments.addImportedAppointmentsAsync(appointments, collectionId);
}
