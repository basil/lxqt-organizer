#include "appointmentservice.h"

#include "appointmentoccurrences.h"
#include "calendaritemstore.h"
#include "calendarsnapshot_p.h"
#include "calendareditormapper.h"
#include "calendarobjectrepository.h"
#include "calendarobjectutils.h"
#include "calendarutils.h"
#include "eventpatcher.h"
#include "recurrenceservice.h"
#include "vdirioscheduler.h"

#include <QDateTime>
#include <QDebug>
#include <QHash>
#include <QLoggingCategory>
#include <QPromise>
#include <QStringList>
#include <QTimeZone>

#include <KCalendarCore/Recurrence>
#include <KCalendarCore/Todo>

#include <algorithm>
#include <utility>

namespace {

Q_LOGGING_CATEGORY(storageLog, "lxqt.organizer.storage")

using CheckedStorageItem = CalendarItemStore::CheckedStorageItem;
using WritableCalendarItem = CalendarItemStore::WritableCalendarItem;

VdirPath ioPathForCollection(const std::optional<Collection> &collection)
{
    if (!collection)
    {
        return VdirPath::fromCanonicalPath(QString());
    }
    return VdirPath::fromCanonicalPath(collection->canonicalPath.isEmpty() ? collection->path : collection->canonicalPath);
}

VdirPath firstIoPathInLockOrder(const QList<std::optional<Collection>> &collections)
{
    QStringList paths;
    for (const std::optional<Collection> &collection : collections)
    {
        const QString path = ioPathForCollection(collection).path();
        if (!path.isEmpty())
        {
            paths.append(path);
        }
    }
    std::sort(paths.begin(), paths.end());
    return VdirPath::fromCanonicalPath(paths.isEmpty() ? QString() : paths.constFirst());
}

template <typename Result> QFuture<Result> completedFuture(Result result)
{
    QPromise<Result> promise;
    QFuture<Result> future = promise.future();
    promise.start();
    promise.addResult(std::move(result));
    promise.finish();
    return future;
}

ImportResult importIoFailure()
{
    ImportResult result;
    result.recordFailure(StorageStatus::IoError);
    return result;
}

ImportResult importFailure(StorageStatus status, int count)
{
    ImportResult result;
    for (int i = 0; i < count; ++i)
    {
        result.recordFailure(status);
    }
    return result;
}

AppointmentSaveResult appointmentSaveIoFailure()
{
    return MoveOutcome::preconditionFailed(StorageStatus::IoError, {}, {});
}

AppointmentSaveResult appointmentSaveFailure(StorageStatus status,
                                             const StorageRef &sourceStorage,
                                             const QString &destinationCollectionId)
{
    StorageRef destinationStorage;
    destinationStorage.collectionId = destinationCollectionId;
    return MoveOutcome::preconditionFailed(status, sourceStorage, destinationStorage);
}

KCalendarCore::MemoryCalendar::Ptr newCalendar()
{
    return KCalendarCore::MemoryCalendar::Ptr(new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));
}

KCalendarCore::MemoryCalendar::Ptr calendarWithEvents(const QList<KCalendarCore::Event::Ptr> &events)
{
    if (events.isEmpty())
    {
        return {};
    }

    KCalendarCore::MemoryCalendar::Ptr calendar = newCalendar();
    for (const KCalendarCore::Event::Ptr &event : events)
    {
        if (event.isNull())
        {
            continue;
        }
        const KCalendarCore::Event::Ptr storedEvent(event->clone());
        if (storedEvent.isNull())
        {
            return {};
        }
        if (!storedEvent->created().isValid())
        {
            storedEvent->setCreated(QDateTime::currentDateTimeUtc());
        }
        if (!calendar->addEvent(storedEvent))
        {
            return {};
        }
    }
    return calendar->events().isEmpty() ? KCalendarCore::MemoryCalendar::Ptr() : calendar;
}

bool calendarContainsUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return false;
    }
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (!event.isNull() && event->uid() == uid)
        {
            return true;
        }
    }
    for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
    {
        if (!todo.isNull() && todo->uid() == uid)
        {
            return true;
        }
    }
    return false;
}

bool calendarHasIncidences(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    return !calendar.isNull() && (!calendar->events().isEmpty() || !calendar->rawTodos().isEmpty());
}

KCalendarCore::Event::Ptr singleEditableEventClone(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    const KCalendarCore::Event::Ptr event = AppointmentOccurrences::editableSingleEvent(calendar);
    return event.isNull() ? KCalendarCore::Event::Ptr() : KCalendarCore::Event::Ptr(event->clone());
}

KCalendarCore::Event::Ptr editableEventForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return {};
    }

    KCalendarCore::Event::Ptr matched;
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (event.isNull() || event->uid() != uid)
        {
            continue;
        }
        if (event->hasRecurrenceId() || event->recurs())
        {
            return {};
        }
        if (!matched.isNull())
        {
            return {};
        }
        matched = event;
    }
    return matched;
}

CalendarObject calendarObjectForEvent(const KCalendarCore::Event::Ptr &event, const QString &collectionId)
{
    KCalendarCore::Event::Ptr storedEvent = event.isNull() ? KCalendarCore::Event::Ptr(new KCalendarCore::Event)
                                                           : KCalendarCore::Event::Ptr(event->clone());
    if (storedEvent.isNull())
    {
        storedEvent.reset(new KCalendarCore::Event);
    }
    if (!storedEvent->created().isValid())
    {
        storedEvent->setCreated(QDateTime::currentDateTimeUtc());
    }

    CalendarObject object;
    object.storage.collectionId = collectionId;
    object.uid = storedEvent->uid();
    object.payload = CalendarSnapshot::eventSnapshot(CalendarSnapshot::cloneEvent(storedEvent));
    return object;
}

CalendarObject calendarObjectForEvents(const QList<KCalendarCore::Event::Ptr> &events, const QString &collectionId)
{
    CalendarObject object;
    object.storage.collectionId = collectionId;
    const KCalendarCore::MemoryCalendar::Ptr calendar = calendarWithEvents(events);
    const QString uid = CalendarObjectUtils::calendarUid(calendar, QString());
    return CalendarSnapshot::calendarObjectSnapshot(
        object.storage, uid, calendar, CalendarSnapshot::PayloadShape::Auto);
}

KCalendarCore::Event::Ptr createEvent(const EventFields &draft)
{
    KCalendarCore::Event::Ptr event = CalendarUtils::createEvent();
    EventPatcher::applyToEvent(event, draft);
    return event;
}

EventFields recurrencePatchForEvent(const EventFields &draft)
{
    return EventFields(draft);
}

} // namespace

class AppointmentService::Impl
{
public:
    explicit Impl(const CollectionService &collections, const VdirIoScheduler &scheduler)
        : calendarItems(collections, scheduler)
    {}

    CalendarItemStore calendarItems;
};

AppointmentService::AppointmentService(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_impl(std::make_unique<Impl>(collections, vdirIo))
{}

AppointmentService::~AppointmentService() = default;

void AppointmentService::clearCache() const
{
    m_impl->calendarItems.clearCache();
}

void AppointmentService::clearCacheForCollections(const QSet<QString> &collectionIds) const
{
    m_impl->calendarItems.clearCacheForCollections(collectionIds);
}

void AppointmentService::retainRepositoriesForCollections(const QList<Collection> &collections) const
{
    m_impl->calendarItems.retainRepositoriesForCollections(collections);
}

StorageStatus AppointmentService::addAppointment(const EventFields &appointment) const
{
    CalendarObject object = calendarObjectForEvent(createEvent(appointment), appointment.collectionId);
    return m_impl->calendarItems.addObject(object).status;
}

ImportResult AppointmentService::addImportedAppointments(const QList<AppointmentImportData> &appointments,
                                                         const QString &collectionId) const
{
    ImportResult result;
    QHash<QString, QList<KCalendarCore::Event::Ptr>> appointmentsByUid;
    QList<KCalendarCore::Event::Ptr> standaloneAppointments;

    for (const AppointmentImportData &imported : appointments)
    {
        KCalendarCore::Event::Ptr event = createEvent(imported.appointment);
        if (event.isNull())
        {
            result.recordFailure(StorageStatus::Unsupported);
            continue;
        }

        const QString uid = imported.uid.trimmed();
        if (!uid.isEmpty())
        {
            event->setUid(uid);
        }
        if (imported.recurrenceId.isValid())
        {
            event->setRecurrenceId(imported.recurrenceId);
            event->setThisAndFuture(imported.thisAndFuture);
        }
        if (!event->hasRecurrenceId())
        {
            if (KCalendarCore::Recurrence *recurrence = event->recurrence())
            {
                for (const QDate &date : imported.exDates)
                {
                    recurrence->addExDate(date);
                }
                for (const QDateTime &dateTime : imported.exDateTimes)
                {
                    recurrence->addExDateTime(dateTime);
                }
            }
        }

        if (uid.isEmpty())
        {
            standaloneAppointments.append(event);
        }
        else
        {
            appointmentsByUid[uid].append(event);
        }
    }

    for (const KCalendarCore::Event::Ptr &event : std::as_const(standaloneAppointments))
    {
        CalendarObject object = calendarObjectForEvent(event, collectionId);
        const StorageStatus status = m_impl->calendarItems.addObject(object).status;
        if (status == StorageStatus::Ok)
        {
            ++result.imported;
        }
        else
        {
            result.recordFailure(status);
        }
    }
    for (const QList<KCalendarCore::Event::Ptr> &events : std::as_const(appointmentsByUid))
    {
        CalendarObject object = calendarObjectForEvents(events, collectionId);
        const StorageStatus status = m_impl->calendarItems.addObject(object).status;
        if (status == StorageStatus::Ok)
        {
            result.imported += events.size();
        }
        else
        {
            for (int i = 0; i < events.size(); ++i)
            {
                result.recordFailure(status);
            }
        }
    }
    return result;
}

StorageResult<CalendarObject> updateSingleEventObject(CalendarItemStore &calendarItems,
                                                      CalendarObject replacement,
                                                      const StorageRef &currentStorage,
                                                      const QString &uid)
{
    StorageResult<CalendarObject> result;
    result.snapshot = replacement;

    WritableCalendarItem item =
        calendarItems.writableItemForUpdate(currentStorage.collectionId, currentStorage.href, currentStorage.etag, uid);
    if (!item.isValid())
    {
        result.status = item.status;
        return result;
    }

    KCalendarCore::MemoryCalendar::Ptr storedCalendar = CalendarSnapshot::calendarForObject(item.object);
    if (storedCalendar.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    const KCalendarCore::Event::Ptr replacementEvent =
        singleEditableEventClone(CalendarSnapshot::calendarForObject(replacement));
    if (replacementEvent.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    const KCalendarCore::Event::Ptr storedEvent = editableEventForUid(storedCalendar, item.object.uid);
    if (storedEvent.isNull())
    {
        result.status = StorageStatus::NotFound;
        return result;
    }
    if (replacementEvent->uid().isEmpty())
    {
        replacementEvent->setUid(item.object.uid);
    }
    if (replacementEvent->uid() != item.object.uid)
    {
        result.status = StorageStatus::Conflict;
        return result;
    }
    if (!storedCalendar->deleteEvent(storedEvent) || !storedCalendar->addEvent(replacementEvent))
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    item.object = CalendarSnapshot::calendarObjectSnapshot(
        item.object.storage, item.object.uid, storedCalendar, CalendarSnapshot::payloadShape(item.object));
    return calendarItems.replaceWritableItem(item);
}

StorageStatus AppointmentService::updateAppointmentSeries(const AppointmentOccurrence &currentOccurrence,
                                                          const EventFields &appointment) const
{
    const OccurrenceRef &occurrence = currentOccurrence.ref;
    WritableCalendarItem item = m_impl->calendarItems.writableItemForUpdate(
        occurrence.storage.collectionId, occurrence.storage.href, occurrence.storage.etag, occurrence.uid);
    if (!item.isValid() || !CalendarSnapshot::hasAppointmentSnapshot(currentOccurrence))
    {
        return item.isValid() ? StorageStatus::Unsupported : item.status;
    }

    const StorageResult<CalendarObject> seriesResult =
        RecurrenceService::updateSeries(item.object, currentOccurrence, recurrencePatchForEvent(appointment));
    if (!seriesResult.isOk())
    {
        qWarning() << "Could not update appointment series" << item.object.uid
                   << storageStatusName(seriesResult.status);
        return seriesResult.status;
    }
    item.object = seriesResult.snapshot;
    return m_impl->calendarItems.replaceWritableItem(item).status;
}

StorageStatus AppointmentService::updateAppointmentOccurrence(const AppointmentOccurrence &currentOccurrence,
                                                              const EventFields &appointment) const
{
    const OccurrenceRef &occurrence = currentOccurrence.ref;
    WritableCalendarItem item = m_impl->calendarItems.writableItemForUpdate(
        occurrence.storage.collectionId, occurrence.storage.href, occurrence.storage.etag, occurrence.uid);
    if (!item.isValid() || !CalendarSnapshot::hasAppointmentSnapshot(currentOccurrence))
    {
        return item.isValid() ? StorageStatus::Unsupported : item.status;
    }

    const StorageResult<CalendarObject> occurrenceResult =
        RecurrenceService::updateOccurrence(item.object, currentOccurrence, recurrencePatchForEvent(appointment));
    if (!occurrenceResult.isOk())
    {
        qWarning() << "Could not update appointment occurrence" << item.object.uid
                   << storageStatusName(occurrenceResult.status);
        return occurrenceResult.status;
    }
    item.object = occurrenceResult.snapshot;
    return m_impl->calendarItems.replaceWritableItem(item).status;
}

StorageMoveResult<CalendarObject> moveSingleEventObject(CalendarItemStore &calendarItems,
                                                        CalendarObject replacement,
                                                        const StorageRef &currentStorage,
                                                        const QString &currentUid,
                                                        const QString &destinationCollectionId)
{
    StorageMoveResult<CalendarObject> result;
    result.snapshot = replacement;

    if (currentStorage.collectionId == destinationCollectionId)
    {
        const StorageRef sourceStorage = currentStorage;
        const StorageResult<CalendarObject> updateResult =
            updateSingleEventObject(calendarItems, replacement, currentStorage, currentUid);
        result.snapshot = updateResult.snapshot;
        result.move = MoveOutcome::update(
            UpdateOutcome{updateResult.status,
                          sourceStorage,
                          updateResult.isOk() ? updateResult.snapshot.storage : replacement.storage});
        return result;
    }
    const auto preconditionFailed = [&replacement, &currentStorage, &destinationCollectionId](StorageStatus status) {
        StorageMoveResult<CalendarObject> result;
        result.snapshot = replacement;
        StorageRef destination;
        destination.collectionId = destinationCollectionId;
        result.move = MoveOutcome::preconditionFailed(status, currentStorage, destination);
        return result;
    };
    if (!currentStorage.isValid())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }

    const CheckedStorageItem checkedSource =
        calendarItems.checkedItemForWrite(currentStorage.collectionId, currentStorage.href, currentStorage.etag);
    if (!checkedSource.isValid())
    {
        return preconditionFailed(checkedSource.status);
    }

    const std::optional<Collection> destinationCollection = calendarItems.calendarForWrite(destinationCollectionId);
    if (!destinationCollection)
    {
        return preconditionFailed(calendarItems.calendarWriteFailureStatus(destinationCollectionId));
    }
    if (!CalendarObjectRepository(*destinationCollection, calendarItems.vdirIo()).isValid())
    {
        return preconditionFailed(StorageStatus::IoError);
    }

    const KCalendarCore::Event::Ptr replacementEvent =
        singleEditableEventClone(CalendarSnapshot::calendarForObject(replacement));
    if (replacementEvent.isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }

    const CalendarObjectRepository::ReadResult storedItem = calendarItems.readCheckedObject(checkedSource);
    if (!storedItem.isOk())
    {
        return preconditionFailed(storedItem.status);
    }
    const KCalendarCore::MemoryCalendar::Ptr storedCalendar = CalendarSnapshot::calendarForObject(storedItem.object);
    if (storedCalendar.isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    if (!storedCalendar->rawTodos().isEmpty() || !AppointmentOccurrences::canEditAsEvent(storedCalendar))
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    const QString uid = CalendarObjectUtils::calendarUid(storedCalendar, QString());
    if (uid.isEmpty())
    {
        return preconditionFailed(StorageStatus::NotFound);
    }
    if (replacementEvent->uid().isEmpty())
    {
        replacementEvent->setUid(uid);
    }
    if (replacementEvent->uid() != uid)
    {
        return preconditionFailed(StorageStatus::Conflict);
    }
    if (!replacementEvent->created().isValid())
    {
        replacementEvent->setCreated(QDateTime::currentDateTimeUtc());
    }

    const KCalendarCore::Event::List storedEvents = storedCalendar->events();
    if (storedEvents.size() != 1 || storedEvents.constFirst().isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    if (!storedCalendar->deleteEvent(storedEvents.constFirst()) || !storedCalendar->addEvent(replacementEvent))
    {
        return preconditionFailed(StorageStatus::IoError);
    }

    CalendarObject inserted;
    inserted.storage.collectionId = destinationCollectionId;
    inserted.uid = uid;
    inserted = CalendarSnapshot::calendarObjectSnapshot(
        inserted.storage, inserted.uid, storedCalendar, CalendarSnapshot::PayloadShape::Event);
    const StorageResult<CalendarObject> createResult = calendarItems.addObject(inserted);
    if (!createResult.isOk())
    {
        StorageMoveResult<CalendarObject> result;
        result.snapshot = replacement;
        result.move = MoveOutcome::destinationCreateFailed(
            createResult.status, checkedSource.storage, createResult.snapshot.storage);
        return result;
    }
    inserted = createResult.snapshot;

    result.move = calendarItems.commitCrossCollectionMove(checkedSource, destinationCollection, inserted.storage);
    if (result.move.sourceRemoveStatus() != StorageStatus::Ok)
    {
        qWarning() << "Could not remove moved source item" << storageRefDescription(result.move.sourceStorage())
                   << storageStatusName(result.move.sourceRemoveStatus());
    }
    if (result.move.rollbackFailed())
    {
        qWarning(storageLog) << "Could not roll back moved appointment item"
                             << storageRefDescription(result.move.destinationStorage())
                             << storageStatusName(result.move.rollbackStatus().value_or(StorageStatus::IoError));
    }
    if (result.move.succeededAndCleanedUp())
    {
        result.snapshot = inserted;
    }
    return result;
}

AppointmentSaveResult AppointmentService::saveAppointment(const AppointmentOccurrence &currentOccurrence,
                                                          const EventFields &appointment,
                                                          const QString &destinationCollectionId) const
{
    if (!CalendarSnapshot::hasAppointmentSnapshot(currentOccurrence))
    {
        return MoveOutcome::update(
            UpdateOutcome{StorageStatus::Unsupported, currentOccurrence.ref.storage, currentOccurrence.ref.storage});
    }

    const WritableCalendarItem item =
        m_impl->calendarItems.writableItemForUpdate(currentOccurrence.ref.storage.collectionId,
                                                    currentOccurrence.ref.storage.href,
                                                    currentOccurrence.ref.storage.etag,
                                                    currentOccurrence.ref.uid);
    if (!item.isValid())
    {
        return MoveOutcome::update(
            UpdateOutcome{item.status, currentOccurrence.ref.storage, currentOccurrence.ref.storage});
    }
    KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(item.object);
    if (calendar.isNull())
    {
        return MoveOutcome::update(
            UpdateOutcome{StorageStatus::Unsupported, currentOccurrence.ref.storage, currentOccurrence.ref.storage});
    }
    const KCalendarCore::Event::Ptr storedEvent = editableEventForUid(calendar, item.object.uid);
    if (storedEvent.isNull())
    {
        return MoveOutcome::update(
            UpdateOutcome{StorageStatus::NotFound, currentOccurrence.ref.storage, currentOccurrence.ref.storage});
    }
    KCalendarCore::Event::Ptr editedEvent(storedEvent->clone());
    if (editedEvent.isNull())
    {
        return MoveOutcome::update(
            UpdateOutcome{StorageStatus::Unsupported, currentOccurrence.ref.storage, currentOccurrence.ref.storage});
    }
    EventPatcher::applyToEvent(editedEvent, appointment);
    CalendarObject replacement = calendarObjectForEvent(editedEvent, currentOccurrence.ref.storage.collectionId);

    const QString targetCollectionId =
        destinationCollectionId.isEmpty() ? currentOccurrence.ref.storage.collectionId : destinationCollectionId;
    if (targetCollectionId != currentOccurrence.ref.storage.collectionId)
    {
        return moveSingleEventObject(m_impl->calendarItems,
                                     replacement,
                                     currentOccurrence.ref.storage,
                                     currentOccurrence.ref.uid,
                                     targetCollectionId)
            .move;
    }

    const StorageResult<CalendarObject> updateResult = updateSingleEventObject(
        m_impl->calendarItems, replacement, currentOccurrence.ref.storage, currentOccurrence.ref.uid);
    return MoveOutcome::update(
        UpdateOutcome{updateResult.status, currentOccurrence.ref.storage, updateResult.snapshot.storage});
}

StorageStatus AppointmentService::deleteAppointment(const OccurrenceRef &occurrence) const
{
    const CheckedStorageItem checked = m_impl->calendarItems.checkedItemForWrite(
        occurrence.storage.collectionId, occurrence.storage.href, occurrence.storage.etag);
    if (!checked.isValid())
    {
        return checked.status;
    }

    const CalendarObjectRepository::ReadResult storedItem = m_impl->calendarItems.readCheckedObject(checked);
    if (!storedItem.isOk())
    {
        return storedItem.status;
    }
    const KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(storedItem.object);

    const QString uid = !occurrence.uid.isEmpty() && calendarContainsUid(calendar, occurrence.uid)
                            ? occurrence.uid
                            : CalendarObjectUtils::calendarUid(calendar, occurrence.uid);
    if (uid.isEmpty())
    {
        return StorageStatus::NotFound;
    }

    bool removed = false;
    const KCalendarCore::Event::List events = calendar->events();
    for (const KCalendarCore::Event::Ptr &event : events)
    {
        if (!event.isNull() && event->uid() == uid)
        {
            removed = calendar->deleteEvent(event) || removed;
        }
    }
    if (!removed)
    {
        return StorageStatus::NotFound;
    }
    if (!calendarHasIncidences(calendar))
    {
        const StorageStatus status = m_impl->calendarItems.removeCheckedItem(checked);
        if (status != StorageStatus::Ok)
        {
            qWarning() << "Could not remove vdir item" << checked.storage.href << storageStatusName(status);
        }
        return status;
    }

    WritableCalendarItem item;
    item.collection = checked.collection;
    item.object.storage = checked.storage;
    item.object = CalendarSnapshot::calendarObjectSnapshot(
        item.object.storage, item.object.uid, calendar, CalendarSnapshot::PayloadShape::Calendar);
    item.object.uid = CalendarObjectUtils::calendarUid(calendar, QString());
    item.status = item.object.uid.isEmpty() ? StorageStatus::NotFound : StorageStatus::Ok;
    return m_impl->calendarItems.replaceWritableItem(item).status;
}

StorageStatus AppointmentService::deleteAppointmentOccurrence(const AppointmentOccurrence &occurrence) const
{
    WritableCalendarItem item = m_impl->calendarItems.writableItemForUpdate(occurrence.ref.storage.collectionId,
                                                                            occurrence.ref.storage.href,
                                                                            occurrence.ref.storage.etag,
                                                                            occurrence.ref.uid);
    if (!item.isValid())
    {
        return item.status;
    }

    const StorageResult<CalendarObject> deleteResult = RecurrenceService::deleteOccurrence(item.object, occurrence.ref);
    if (!deleteResult.isOk())
    {
        qWarning() << "Could not delete appointment occurrence" << item.object.uid
                   << storageStatusName(deleteResult.status);
        return deleteResult.status;
    }

    item.object = deleteResult.snapshot;
    return m_impl->calendarItems.replaceWritableItem(item).status;
}

QFuture<StorageStatus> AppointmentService::addAppointmentAsync(const EventFields &appointment) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection =
        m_impl->calendarItems.calendarForWrite(appointment.collectionId);
    if (!collection)
    {
        return completedFuture(m_impl->calendarItems.calendarWriteFailureStatus(appointment.collectionId));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(path, QStringLiteral("appointment add"), StorageStatus::IoError, [this, appointment] {
        return addAppointment(appointment);
    });
}

QFuture<ImportResult> AppointmentService::addImportedAppointmentsAsync(const QList<AppointmentImportData> &appointments,
                                                                       const QString &collectionId) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection = m_impl->calendarItems.calendarForWrite(collectionId);
    if (!collection)
    {
        return completedFuture(importFailure(m_impl->calendarItems.calendarWriteFailureStatus(collectionId),
                                             appointments.size()));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(importFailure(StorageStatus::IoError, appointments.size()));
    }
    return scheduler.submit(
        path, QStringLiteral("appointment import"), importIoFailure(), [this, appointments, collectionId] {
            return addImportedAppointments(appointments, collectionId);
        });
}

QFuture<StorageStatus> AppointmentService::updateAppointmentSeriesAsync(const AppointmentOccurrence &currentOccurrence,
                                                                        const EventFields &appointment) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection =
        m_impl->calendarItems.calendarForRead(currentOccurrence.ref.storage.collectionId);
    if (!collection)
    {
        return completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(path,
                            QStringLiteral("appointment series update"),
                            StorageStatus::IoError,
                            [this, currentOccurrence, appointment] {
                                return updateAppointmentSeries(currentOccurrence, appointment);
                            });
}

QFuture<StorageStatus>
AppointmentService::updateAppointmentOccurrenceAsync(const AppointmentOccurrence &currentOccurrence,
                                                     const EventFields &appointment) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection =
        m_impl->calendarItems.calendarForRead(currentOccurrence.ref.storage.collectionId);
    if (!collection)
    {
        return completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(path,
                            QStringLiteral("appointment occurrence update"),
                            StorageStatus::IoError,
                            [this, currentOccurrence, appointment] {
                                return updateAppointmentOccurrence(currentOccurrence, appointment);
                            });
}

QFuture<AppointmentSaveResult> AppointmentService::saveAppointmentAsync(const AppointmentOccurrence &currentOccurrence,
                                                                        const EventFields &appointment,
                                                                        const QString &destinationCollectionId) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> source =
        m_impl->calendarItems.calendarForRead(currentOccurrence.ref.storage.collectionId);
    const QString targetCollectionId =
        destinationCollectionId.isEmpty() ? currentOccurrence.ref.storage.collectionId : destinationCollectionId;
    if (!source)
    {
        return completedFuture(
            appointmentSaveFailure(StorageStatus::NotFound, currentOccurrence.ref.storage, targetCollectionId));
    }

    std::optional<Collection> destination;
    if (targetCollectionId != currentOccurrence.ref.storage.collectionId)
    {
        destination = m_impl->calendarItems.calendarForWrite(targetCollectionId);
    }
    const VdirPath path = firstIoPathInLockOrder({source, destination});
    if (!path.isValid())
    {
        return completedFuture(
            appointmentSaveFailure(StorageStatus::IoError, currentOccurrence.ref.storage, targetCollectionId));
    }
    return scheduler.submit(
        path,
        QStringLiteral("appointment save"),
        appointmentSaveIoFailure(),
        [this, currentOccurrence, appointment, destinationCollectionId] {
            return saveAppointment(currentOccurrence, appointment, destinationCollectionId);
        });
}

QFuture<StorageStatus> AppointmentService::deleteAppointmentAsync(const OccurrenceRef &occurrence) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection =
        m_impl->calendarItems.calendarForRead(occurrence.storage.collectionId);
    if (!collection)
    {
        return completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(path, QStringLiteral("appointment delete"), StorageStatus::IoError, [this, occurrence] {
        return deleteAppointment(occurrence);
    });
}

QFuture<StorageStatus>
AppointmentService::deleteAppointmentOccurrenceAsync(const AppointmentOccurrence &occurrence) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection =
        m_impl->calendarItems.calendarForRead(occurrence.ref.storage.collectionId);
    if (!collection)
    {
        return completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(
        path, QStringLiteral("appointment occurrence delete"), StorageStatus::IoError, [this, occurrence] {
            return deleteAppointmentOccurrence(occurrence);
        });
}
