#include "calendaritemstore.h"

#include "calendarobjectutils.h"

#include <QDebug>

#include <KCalendarCore/Todo>

namespace {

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

} // namespace

CalendarItemStore::CalendarItemStore(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_items(collections, vdirIo)
{}

std::optional<Collection> CalendarItemStore::calendarForRead(const QString &collectionId) const
{
    return m_items.collectionForRead(collectionId);
}

std::optional<Collection> CalendarItemStore::calendarForWrite(const QString &collectionId) const
{
    return m_items.collectionForWrite(collectionId);
}

const VdirIoScheduler &CalendarItemStore::vdirIo() const
{
    return m_items.vdirIo();
}

StorageStatus CalendarItemStore::calendarWriteFailureStatus(const QString &collectionId) const
{
    return m_items.writeFailureStatus(collectionId);
}

std::shared_ptr<CalendarObjectRepository> CalendarItemStore::repositoryForCollection(const Collection &collection) const
{
    return m_items.repositoryForCollection(collection);
}

CalendarItemStore::CheckedStorageItem
CalendarItemStore::checkedItemForWrite(const QString &collectionId, const QString &href, const QString &etag) const
{
    return m_items.checkedItemForWrite(collectionId, href, etag);
}

CalendarObjectRepository::ReadResult CalendarItemStore::readCheckedObject(const CheckedStorageItem &checked) const
{
    if (!checked.isValid())
    {
        CalendarObjectRepository::ReadResult result;
        result.status = checked.status == StorageStatus::Ok ? StorageStatus::IoError : checked.status;
        return result;
    }

    return repositoryForCollection(*checked.collection)->readCurrentObject(checked.storage.href, checked.storage.etag);
}

CalendarItemStore::WritableCalendarItem CalendarItemStore::writableItemForUpdate(const QString &collectionId,
                                                                                 const QString &href,
                                                                                 const QString &etag,
                                                                                 const QString &fallbackUid) const
{
    const CheckedStorageItem checked = checkedItemForWrite(collectionId, href, etag);
    if (!checked.isValid())
    {
        WritableCalendarItem item;
        item.status = checked.status;
        return item;
    }

    const CalendarObjectRepository::ReadResult readResult = readCheckedObject(checked);
    if (!readResult.isOk())
    {
        WritableCalendarItem item;
        item.status = readResult.status;
        return item;
    }

    const CalendarObject stored = readResult.object;
    const KCalendarCore::MemoryCalendar::Ptr storedCalendar = CalendarSnapshot::calendarForObject(stored);
    const QString uid = !fallbackUid.isEmpty() && calendarContainsUid(storedCalendar, fallbackUid)
                            ? fallbackUid
                            : CalendarObjectUtils::calendarUid(storedCalendar, fallbackUid);
    if (uid.isEmpty())
    {
        WritableCalendarItem item;
        item.status = StorageStatus::NotFound;
        return item;
    }

    WritableCalendarItem item;
    item.collection = checked.collection;
    item.object = stored;
    item.object.storage = checked.storage;
    item.object.uid = uid;
    item.status = StorageStatus::Ok;
    return item;
}

StorageResult<CalendarObject> CalendarItemStore::addObject(CalendarObject object) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;

    const std::optional<Collection> collection = calendarForWrite(object.storage.collectionId);
    if (!CalendarSnapshot::hasCalendarObjectPayload(object))
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    if (!collection)
    {
        result.status = calendarWriteFailureStatus(object.storage.collectionId);
        return result;
    }

    const std::shared_ptr<CalendarObjectRepository> repository = repositoryForCollection(*collection);
    if (!repository->isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    result = repository->addObject(object);
    if (!result.isOk())
    {
        qWarning() << "Could not add calendar item" << storageStatusName(result.status);
    }
    return result;
}

StorageResult<CalendarObject> CalendarItemStore::replaceObject(CalendarObject object) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;

    const std::optional<Collection> collection = calendarForWrite(object.storage.collectionId);
    if (object.storage.href.isEmpty() || !CalendarSnapshot::hasCalendarObjectPayload(object))
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    if (!collection)
    {
        result.status = calendarWriteFailureStatus(object.storage.collectionId);
        return result;
    }

    const std::shared_ptr<CalendarObjectRepository> repository = repositoryForCollection(*collection);
    if (!repository->isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    result = repository->replaceObject(object);
    if (!result.isOk())
    {
        qWarning() << "Could not update calendar item" << object.storage.href << storageStatusName(result.status);
    }
    return result;
}

StorageResult<CalendarObject> CalendarItemStore::replaceWritableItem(WritableCalendarItem item) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = item.object;

    if (!item.isValid())
    {
        result.status = item.status;
        return result;
    }

    return replaceObject(item.object);
}

StorageStatus CalendarItemStore::removeCheckedItem(const CheckedStorageItem &checked) const
{
    if (!checked.isValid())
    {
        return checked.status;
    }

    return m_items.removeCheckedItem(checked);
}

StorageStatus CalendarItemStore::removeWritableItem(const WritableCalendarItem &item) const
{
    if (!item.isValid())
    {
        return item.status;
    }

    return repositoryForCollection(*item.collection)->remove(item.object.storage);
}

StorageStatus CalendarItemStore::rollbackInsertedItem(const std::optional<Collection> &collection,
                                                      const StorageRef &inserted) const
{
    if (!collection)
    {
        return StorageStatus::NotFound;
    }

    return m_items.rollbackInsertedItem(collection, inserted);
}

MoveOutcome CalendarItemStore::commitCrossCollectionMove(const CheckedStorageItem &source,
                                                         const std::optional<Collection> &destinationCollection,
                                                         const StorageRef &inserted) const
{
    return m_items.commitCrossCollectionMove(source, destinationCollection, inserted);
}

MoveOutcome CalendarItemStore::commitCrossCollectionMove(const WritableCalendarItem &source,
                                                         const std::optional<Collection> &destinationCollection,
                                                         const StorageRef &inserted) const
{
    CheckedStorageItem checked;
    checked.collection = source.collection;
    checked.storage = source.object.storage;
    checked.status = source.status;
    return commitCrossCollectionMove(checked, destinationCollection, inserted);
}

void CalendarItemStore::clearCache() const
{
    m_items.clearCache();
}

void CalendarItemStore::clearCacheForCollections(const QSet<QString> &collectionIds) const
{
    m_items.clearCacheForCollections(collectionIds);
}

void CalendarItemStore::retainRepositoriesForCollections(const QList<Collection> &collections) const
{
    m_items.retainRepositoriesForCollections(collections);
}
