#ifndef APPOINTMENTSERVICE_H
#define APPOINTMENTSERVICE_H

#include "appointmentcommands.h"
#include "calendarsnapshot.h"
#include "calendareditordata.h"
#include "collectionservice.h"
#include "itemidentity.h"
#include "storageoperationresult.h"

#include <QList>
#include <QFuture>
#include <QSet>
#include <QString>

#include <memory>
using AppointmentSaveResult = MoveOutcome;

class VdirIoScheduler;

// @thread any-thread; caches live behind store mutexes and writes use VdirIoScheduler.
class AppointmentService
{
public:
    explicit AppointmentService(const CollectionService &collections, const VdirIoScheduler &vdirIo);
    ~AppointmentService();

    StorageStatus addAppointment(const EventFields &appointment) const;
    ImportResult addImportedAppointments(const QList<AppointmentImportData> &appointments,
                                         const QString &collectionId) const;
    StorageStatus updateAppointmentSeries(const AppointmentOccurrence &currentOccurrence,
                                          const EventFields &appointment) const;
    StorageStatus updateAppointmentOccurrence(const AppointmentOccurrence &currentOccurrence,
                                              const EventFields &appointment) const;
    AppointmentSaveResult saveAppointment(const AppointmentOccurrence &currentOccurrence,
                                          const EventFields &appointment,
                                          const QString &destinationCollectionId) const;
    StorageStatus deleteAppointment(const OccurrenceRef &occurrence) const;
    StorageStatus deleteAppointmentOccurrence(const AppointmentOccurrence &occurrence) const;
    // Async methods submit storage work directly to VdirIoScheduler.
    QFuture<StorageStatus> addAppointmentAsync(const EventFields &appointment) const;
    QFuture<ImportResult> addImportedAppointmentsAsync(const QList<AppointmentImportData> &appointments,
                                                       const QString &collectionId) const;
    QFuture<StorageStatus> updateAppointmentSeriesAsync(const AppointmentOccurrence &currentOccurrence,
                                                        const EventFields &appointment) const;
    QFuture<StorageStatus> updateAppointmentOccurrenceAsync(const AppointmentOccurrence &currentOccurrence,
                                                            const EventFields &appointment) const;
    QFuture<AppointmentSaveResult> saveAppointmentAsync(const AppointmentOccurrence &currentOccurrence,
                                                        const EventFields &appointment,
                                                        const QString &destinationCollectionId) const;
    QFuture<StorageStatus> deleteAppointmentAsync(const OccurrenceRef &occurrence) const;
    QFuture<StorageStatus> deleteAppointmentOccurrenceAsync(const AppointmentOccurrence &occurrence) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;
    void retainRepositoriesForCollections(const QList<Collection> &collections) const;

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // APPOINTMENTSERVICE_H
