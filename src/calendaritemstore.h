#ifndef CALENDARITEMSTORE_H
#define CALENDARITEMSTORE_H

#include "calendarsnapshot.h"
#include "calendarobjectrepository.h"
#include "collectionservice.h"
#include "itemstore.h"
#include "storageoperationresult.h"

#include <QSet>

#include <optional>
#include <memory>

class VdirIoScheduler;

// @thread any-thread-with-mutex; cache state is mutex-protected by ItemStore.
class CalendarItemStore
{
public:
    using CheckedStorageItem = ItemStore<CalendarObjectRepository, CollectionKind::Calendar>::CheckedItem;

    struct WritableCalendarItem
    {
        std::optional<Collection> collection;
        CalendarObject object;
        StorageStatus status = StorageStatus::IoError;

        bool isValid() const
        {
            return status == StorageStatus::Ok && collection.has_value() && object.storage.isValid() &&
                   CalendarSnapshot::hasCalendarObjectPayload(object) && !object.uid.isEmpty();
        }
    };

    explicit CalendarItemStore(const CollectionService &collections, const VdirIoScheduler &vdirIo);

    std::optional<Collection> calendarForRead(const QString &collectionId) const;
    std::optional<Collection> calendarForWrite(const QString &collectionId) const;
    const VdirIoScheduler &vdirIo() const;
    StorageStatus calendarWriteFailureStatus(const QString &collectionId) const;

    CheckedStorageItem checkedItemForWrite(const QString &collectionId, const QString &href, const QString &etag) const;
    CalendarObjectRepository::ReadResult readCheckedObject(const CheckedStorageItem &checked) const;
    WritableCalendarItem writableItemForUpdate(const QString &collectionId,
                                               const QString &href,
                                               const QString &etag,
                                               const QString &fallbackUid) const;

    StorageResult<CalendarObject> addObject(CalendarObject object) const;
    StorageResult<CalendarObject> replaceObject(CalendarObject object) const;
    StorageResult<CalendarObject> replaceWritableItem(WritableCalendarItem item) const;
    StorageStatus removeCheckedItem(const CheckedStorageItem &checked) const;
    StorageStatus removeWritableItem(const WritableCalendarItem &item) const;
    StorageStatus rollbackInsertedItem(const std::optional<Collection> &collection, const StorageRef &inserted) const;
    MoveOutcome commitCrossCollectionMove(const CheckedStorageItem &source,
                                          const std::optional<Collection> &destinationCollection,
                                          const StorageRef &inserted) const;
    MoveOutcome commitCrossCollectionMove(const WritableCalendarItem &source,
                                          const std::optional<Collection> &destinationCollection,
                                          const StorageRef &inserted) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;
    void retainRepositoriesForCollections(const QList<Collection> &collections) const;

private:
    std::shared_ptr<CalendarObjectRepository> repositoryForCollection(const Collection &collection) const;

    ItemStore<CalendarObjectRepository, CollectionKind::Calendar> m_items;
};

#endif // CALENDARITEMSTORE_H
