#ifndef COLLECTIONSERVICE_H
#define COLLECTIONSERVICE_H

#include "collectionresolver.h"
#include "collectiontypes.h"
#include "storageresult.h"

#include <QFuture>
#include <QList>
#include <QString>

#include <functional>
#include <memory>
#include <optional>

class CollectionCatalog;
class VdirIoScheduler;

// @thread any-thread; catalog access is snapshot-based and vdir writes use the scheduler.
class CollectionService : public CollectionResolver
{
public:
    using CatalogAccessor = std::function<std::shared_ptr<const CollectionCatalog>()>;

    explicit CollectionService(const std::shared_ptr<const CollectionCatalog> &catalog, const VdirIoScheduler &vdirIo);
    explicit CollectionService(CatalogAccessor catalogAccessor, const VdirIoScheduler &vdirIo);

    std::shared_ptr<const CollectionCatalog> catalogSnapshot() const;
    QList<Collection> calendarList() const;
    QList<Collection> addressBookList() const;
    std::optional<Collection> defaultCalendar() const;
    std::optional<Collection> defaultAddressBook() const;
    std::optional<Collection> calendarForRead(const QString &collectionId) const override;
    std::optional<Collection> addressBookForRead(const QString &collectionId) const override;
    std::optional<Collection> calendarForWrite(const QString &collectionId) const override;
    std::optional<Collection> addressBookForWrite(const QString &collectionId) const override;
    StorageStatus calendarWriteFailureStatus(const QString &collectionId) const override;
    StorageStatus addressBookWriteFailureStatus(const QString &collectionId) const override;

    bool isCalendarWritable(const QString &collectionId) const;
    bool isAddressBookWritable(const QString &collectionId) const;
    bool isMetadataWritable(CollectionKind kind, const QString &collectionId) const;
    StorageStatus updateMetadata(CollectionKind kind,
                                 const QString &collectionId,
                                 const QString &displayName,
                                 const QString &color) const;
    QFuture<StorageStatus> updateMetadataAsync(CollectionKind kind,
                                               const QString &collectionId,
                                               const QString &displayName,
                                               const QString &color) const;

private:
    CatalogAccessor m_catalogAccessor;
    const VdirIoScheduler &m_vdirIo;
};

#endif // COLLECTIONSERVICE_H
