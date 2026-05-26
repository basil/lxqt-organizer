#include "eventservice.h"

#include "eventoccurrences.h"
#include "calendarmover.h"
#include "calendaritemstore.h"
#include "completedfuture.h"
#include "calendarsnapshot_p.h"
#include "calendareditormapper.h"
#include "calendarobjectmutator.h"
#include "calendarobjectrepository.h"
#include "calendarvalidation.h"
#include "eventreader.h"
#include "eventdatetime.h"
#include "eventpatcher.h"
#include "storagelog.h"
#include "vdirioscheduler.h"

#include <QDateTime>
#include <QDebug>
#include <QPromise>

#include <KCalendarCore/Todo>

#include <utility>

namespace {

using CheckedStorageItem = CalendarItemStore::CheckedStorageItem;
using WritableCalendarItem = CalendarItemStore::WritableCalendarItem;

EventService::EventAddResult eventAddFailure(StorageStatus status, const EventFields &event)
{
    EventService::EventAddResult result;
    result.status = status;
    result.snapshot.storage.collectionId = event.collectionId;
    return result;
}

EventService::EventMoveResult eventMoveIoFailure()
{
    EventService::EventMoveResult result;
    result.move = MoveOutcome::preconditionFailed(StorageStatus::IoError, {}, {});
    return result;
}

EventService::EventUpdateResult eventUpdateIoFailure(const EventOccurrence &occurrence)
{
    EventService::EventUpdateResult result;
    result.status = StorageStatus::IoError;
    result.snapshot.storage = occurrence.ref.storage;
    return result;
}

EventService::EventMoveResult
eventMoveFailure(StorageStatus status, const StorageRef &sourceStorage, const QString &destinationCollectionId)
{
    StorageRef destinationStorage;
    destinationStorage.collectionId = destinationCollectionId;
    EventService::EventMoveResult result;
    result.snapshot.storage = sourceStorage;
    result.move = MoveOutcome::preconditionFailed(status, sourceStorage, destinationStorage);
    return result;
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

KCalendarCore::Event::Ptr singleEditableEventClone(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    const KCalendarCore::Event::Ptr event = EventOccurrences::editableSingleEvent(calendar);
    return event.isNull() ? KCalendarCore::Event::Ptr() : KCalendarCore::Event::Ptr(event->clone());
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

KCalendarCore::Event::Ptr createEvent(const EventFields &draft)
{
    KCalendarCore::Event::Ptr event = EventDateTime::createEvent();
    EventPatcher::applyToEvent(event, draft);
    return event;
}

} // namespace

class EventService::Impl
{
public:
    explicit Impl(const CollectionService &collections, const VdirIoScheduler &scheduler)
        : calendarItems(collections, scheduler)
    {}

    CalendarItemStore calendarItems;
    const EventReader *eventReader = nullptr;
};

EventService::EventService(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_impl(std::make_unique<Impl>(collections, vdirIo))
{}

EventService::~EventService() = default;

void EventService::clearCache() const
{
    m_impl->calendarItems.clearCache();
}

void EventService::clearCacheForCollections(const QSet<QString> &collectionIds) const
{
    m_impl->calendarItems.clearCacheForCollections(collectionIds);
}

void EventService::retainRepositoriesForCollections(const QList<Collection> &collections) const
{
    m_impl->calendarItems.retainRepositoriesForCollections(collections);
}

void EventService::setEventReader(const EventReader *reader)
{
    m_impl->eventReader = reader;
}

void EventService::invalidateReaderItem(const StorageRef &storage) const
{
    if (m_impl->eventReader)
    {
        m_impl->eventReader->invalidateItem(itemKeyForStorage(storage));
    }
}

EventService::EventAddResult EventService::addEvent(const EventFields &event) const
{
    CalendarObject object = calendarObjectForEvent(createEvent(event), event.collectionId);
    EventAddResult result = m_impl->calendarItems.addObject(object);
    if (result.isOk())
    {
        invalidateReaderItem(result.snapshot.storage);
    }
    return result;
}

EventService::EventUpdateResult
EventService::updateEvent(const EventOccurrence &currentOccurrence,
                                      const EventFields &event) const
{
    const EventMoveResult saveResult =
        moveEventObject(currentOccurrence, event, currentOccurrence.ref.storage.collectionId);
    EventUpdateResult result;
    result.status = saveResult.move.storageStatus();
    result.snapshot = saveResult.snapshot;
    if (result.isOk())
    {
        invalidateReaderItem(currentOccurrence.ref.storage);
        invalidateReaderItem(result.snapshot.storage);
    }
    return result;
}

EventService::EventMoveResult
EventService::moveEvent(const EventOccurrence &currentOccurrence,
                                    const EventFields &event,
                                    const QString &destinationCollectionId) const
{
    EventMoveResult result = moveEventObject(currentOccurrence, event, destinationCollectionId);
    if (result.isOk())
    {
        invalidateReaderItem(currentOccurrence.ref.storage);
        invalidateReaderItem(result.snapshot.storage);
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

    KCalendarCore::MemoryCalendar::Ptr storedCalendar = CalendarSnapshot::mutableCalendarForObject(item.object);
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
    const KCalendarCore::Event::Ptr storedEvent =
        CalendarObjectMutator::editableEventForUid(storedCalendar, item.object.uid);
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
    if (!CalendarObjectMutator::replaceEventByUid(storedCalendar, item.object.uid, replacementEvent))
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    item.object = CalendarSnapshot::calendarObjectSnapshot(
        item.object.storage, item.object.uid, storedCalendar, CalendarSnapshot::payloadShape(item.object));
    return calendarItems.replaceWritableItem(item);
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
    const KCalendarCore::MemoryCalendar::Ptr storedCalendar =
        CalendarSnapshot::mutableCalendarForObject(storedItem.object);
    if (storedCalendar.isNull())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    if (!storedCalendar->rawTodos().isEmpty() || !EventOccurrences::canEditAsEvent(storedCalendar))
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }
    const QString uid = CalendarValidation::calendarUid(storedCalendar, QString());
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

    if (!CalendarObjectMutator::replaceSingleEvent(storedCalendar, replacementEvent))
    {
        return preconditionFailed(StorageStatus::IoError);
    }

    CalendarObject inserted;
    inserted.storage.collectionId = destinationCollectionId;
    inserted.uid = uid;
    inserted = CalendarSnapshot::calendarObjectSnapshot(
        inserted.storage, inserted.uid, storedCalendar, CalendarSnapshot::PayloadShape::Event);
    return CalendarMover::moveObject<StorageMoveResult<CalendarObject>>(
        calendarItems,
        checkedSource,
        checkedSource.storage,
        destinationCollection,
        inserted,
        replacement,
        QStringLiteral("Could not remove moved source item"),
        QStringLiteral("Could not roll back moved event item"),
        [](const CalendarObject &moved) { return moved; });
}

EventService::EventMoveResult
EventService::moveEventObject(const EventOccurrence &currentOccurrence,
                                    const EventFields &event,
                                    const QString &destinationCollectionId) const
{
    const auto updateResultFor = [](StorageStatus status, const StorageRef &source, CalendarObject snapshot = {}) {
        EventService::EventMoveResult result;
        if (!snapshot.storage.isValid())
        {
            snapshot.storage = source;
        }
        result.snapshot = snapshot;
        result.move = MoveOutcome::update(UpdateOutcome{status, source, snapshot.storage});
        return result;
    };

    if (!CalendarSnapshot::hasEventSnapshot(currentOccurrence))
    {
        return updateResultFor(StorageStatus::Unsupported, currentOccurrence.ref.storage);
    }

    const WritableCalendarItem item =
        m_impl->calendarItems.writableItemForUpdate(currentOccurrence.ref.storage.collectionId,
                                                    currentOccurrence.ref.storage.href,
                                                    currentOccurrence.ref.storage.etag,
                                                    currentOccurrence.ref.uid);
    if (!item.isValid())
    {
        return updateResultFor(item.status, currentOccurrence.ref.storage);
    }
    KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(item.object);
    if (calendar.isNull())
    {
        return updateResultFor(StorageStatus::Unsupported, currentOccurrence.ref.storage, item.object);
    }
    const KCalendarCore::Event::Ptr storedEvent = CalendarObjectMutator::editableEventForUid(calendar, item.object.uid);
    if (storedEvent.isNull())
    {
        return updateResultFor(StorageStatus::NotFound, currentOccurrence.ref.storage, item.object);
    }
    const QString targetCollectionId =
        destinationCollectionId.isEmpty() ? currentOccurrence.ref.storage.collectionId : destinationCollectionId;
    const bool moving = targetCollectionId != currentOccurrence.ref.storage.collectionId;
    const EventPatcher::Options changedOptions = EventPatcher::changedOptionsForEvent(storedEvent, event);
    const bool metadataCleanup = storedEvent->recurs() || !storedEvent->alarms().isEmpty();
    if (!moving && !metadataCleanup && !EventPatcher::hasChanges(changedOptions))
    {
        return updateResultFor(StorageStatus::Ok, currentOccurrence.ref.storage, item.object);
    }

    KCalendarCore::Event::Ptr editedEvent(storedEvent->clone());
    if (editedEvent.isNull())
    {
        return updateResultFor(StorageStatus::Unsupported, currentOccurrence.ref.storage, item.object);
    }
    EventPatcher::applyToEvent(editedEvent, event, changedOptions);
    CalendarObject replacement = calendarObjectForEvent(editedEvent, currentOccurrence.ref.storage.collectionId);

    if (moving)
    {
        return moveSingleEventObject(m_impl->calendarItems,
                                     replacement,
                                     currentOccurrence.ref.storage,
                                     currentOccurrence.ref.uid,
                                     targetCollectionId);
    }

    const StorageResult<CalendarObject> updateResult = updateSingleEventObject(
        m_impl->calendarItems, replacement, currentOccurrence.ref.storage, currentOccurrence.ref.uid);
    return updateResultFor(updateResult.status, currentOccurrence.ref.storage, updateResult.snapshot);
}

StorageStatus EventService::deleteEvent(const OccurrenceRef &occurrence) const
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
    const KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::mutableCalendarForObject(storedItem.object);

    const QString uid = !occurrence.uid.isEmpty() && calendarContainsUid(calendar, occurrence.uid)
                            ? occurrence.uid
                            : CalendarValidation::calendarUid(calendar, occurrence.uid);
    if (uid.isEmpty())
    {
        return StorageStatus::NotFound;
    }

    if (!CalendarObjectMutator::removeEventsByUid(calendar, uid))
    {
        return StorageStatus::NotFound;
    }
    if (!CalendarObjectMutator::hasIncidences(calendar))
    {
        const StorageStatus status = m_impl->calendarItems.removeCheckedItem(checked);
        if (status != StorageStatus::Ok)
        {
            qWarning(storageLog) << "Could not remove vdir item" << checked.storage.href << storageStatusName(status);
        }
        else
        {
            invalidateReaderItem(checked.storage);
        }
        return status;
    }

    WritableCalendarItem item;
    item.collection = checked.collection;
    item.object.storage = checked.storage;
    item.object = CalendarSnapshot::calendarObjectSnapshot(
        item.object.storage, item.object.uid, calendar, CalendarSnapshot::PayloadShape::Calendar);
    item.object.uid = CalendarValidation::calendarUid(calendar, QString());
    item.status = item.object.uid.isEmpty() ? StorageStatus::NotFound : StorageStatus::Ok;
    const StorageResult<CalendarObject> result = m_impl->calendarItems.replaceWritableItem(item);
    if (result.isOk())
    {
        invalidateReaderItem(checked.storage);
        invalidateReaderItem(result.snapshot.storage);
    }
    return result.status;
}

QFuture<EventService::EventAddResult>
EventService::addEventAsync(const EventFields &event) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection = m_impl->calendarItems.calendarForWrite(event.collectionId);
    if (!collection)
    {
        return CalendarIoUtils::completedFuture(eventAddFailure(
            m_impl->calendarItems.calendarWriteFailureStatus(event.collectionId), event));
    }
    const VdirPath path = VdirPath::fromCollection(*collection);
    if (!path.isValid())
    {
        return CalendarIoUtils::completedFuture(eventAddFailure(StorageStatus::IoError, event));
    }
    return scheduler.submit(path,
                            QStringLiteral("event add"),
                            eventAddFailure(StorageStatus::IoError, event),
                            [this, event] { return addEvent(event); });
}

QFuture<EventService::EventUpdateResult>
EventService::updateEventAsync(const EventOccurrence &currentOccurrence,
                                           const EventFields &event) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection =
        m_impl->calendarItems.calendarForRead(currentOccurrence.ref.storage.collectionId);
    if (!collection)
    {
        EventUpdateResult result;
        result.status = StorageStatus::NotFound;
        result.snapshot.storage = currentOccurrence.ref.storage;
        return CalendarIoUtils::completedFuture(result);
    }
    const VdirPath path = VdirPath::fromCollection(*collection);
    if (!path.isValid())
    {
        return CalendarIoUtils::completedFuture(eventUpdateIoFailure(currentOccurrence));
    }
    return scheduler.submit(
        path,
        QStringLiteral("event update"),
        eventUpdateIoFailure(currentOccurrence),
        [this, currentOccurrence, event] { return updateEvent(currentOccurrence, event); });
}

QFuture<EventService::EventMoveResult>
EventService::moveEventAsync(const EventOccurrence &currentOccurrence,
                                         const EventFields &event,
                                         const QString &destinationCollectionId) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> source =
        m_impl->calendarItems.calendarForRead(currentOccurrence.ref.storage.collectionId);
    const QString targetCollectionId =
        destinationCollectionId.isEmpty() ? currentOccurrence.ref.storage.collectionId : destinationCollectionId;
    if (!source)
    {
        return CalendarIoUtils::completedFuture(
            eventMoveFailure(StorageStatus::NotFound, currentOccurrence.ref.storage, targetCollectionId));
    }

    if (targetCollectionId == currentOccurrence.ref.storage.collectionId)
    {
        const VdirPath path = VdirPath::fromCollection(*source);
        if (!path.isValid())
        {
            return CalendarIoUtils::completedFuture(
                eventMoveFailure(StorageStatus::IoError, currentOccurrence.ref.storage, targetCollectionId));
        }
        return scheduler.submit(path,
                                QStringLiteral("event same-collection move"),
                                eventMoveIoFailure(),
                                [this, currentOccurrence, event, destinationCollectionId] {
                                    return moveEvent(currentOccurrence, event, destinationCollectionId);
                                });
    }

    const std::optional<Collection> destination = m_impl->calendarItems.calendarForWrite(targetCollectionId);
    if (!destination)
    {
        return CalendarIoUtils::completedFuture(
            eventMoveFailure(m_impl->calendarItems.calendarWriteFailureStatus(targetCollectionId),
                                   currentOccurrence.ref.storage,
                                   targetCollectionId));
    }
    const VdirPath sourcePath = VdirPath::fromCollection(*source);
    const VdirPath destinationPath = VdirPath::fromCollection(*destination);
    return scheduler.submitComposite({sourcePath, destinationPath},
                                     QStringLiteral("event cross-collection move"),
                                     eventMoveIoFailure(),
                                     [this, currentOccurrence, event, destinationCollectionId] {
                                         return moveEvent(
                                             currentOccurrence, event, destinationCollectionId);
                                     });
}

QFuture<StorageStatus> EventService::deleteEventAsync(const OccurrenceRef &occurrence) const
{
    const VdirIoScheduler &scheduler = m_impl->calendarItems.vdirIo();
    const std::optional<Collection> collection = m_impl->calendarItems.calendarForRead(occurrence.storage.collectionId);
    if (!collection)
    {
        return CalendarIoUtils::completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = VdirPath::fromCollection(*collection);
    if (!path.isValid())
    {
        return CalendarIoUtils::completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(path, QStringLiteral("event delete"), StorageStatus::IoError, [this, occurrence] {
        return deleteEvent(occurrence);
    });
}
