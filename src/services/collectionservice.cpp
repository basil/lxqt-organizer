#include "collectionservice.h"

#include "collectioncatalog.h"
#include "completedfuture.h"
#include "vdiritemrepository.h"
#include "vdirioscheduler.h"

#include <memory>

CollectionService::CollectionService(const std::shared_ptr<const CollectionCatalog> &catalog,
                                     const VdirIoScheduler &vdirIo)
    : CollectionService([catalog]() { return catalog; }, vdirIo)
{}

CollectionService::CollectionService(CatalogAccessor catalogAccessor, const VdirIoScheduler &vdirIo)
    : m_catalogAccessor(std::move(catalogAccessor))
    , m_vdirIo(vdirIo)
{}

std::shared_ptr<const CollectionCatalog> CollectionService::catalogSnapshot() const
{
    return m_catalogAccessor ? m_catalogAccessor() : std::make_shared<const CollectionCatalog>();
}

QList<Collection> CollectionService::calendarList() const
{
    const auto catalog = catalogSnapshot();
    return catalog->calendarList();
}

QList<Collection> CollectionService::addressBookList() const
{
    const auto catalog = catalogSnapshot();
    return catalog->addressBookList();
}

std::optional<Collection> CollectionService::defaultCalendar() const
{
    const auto catalog = catalogSnapshot();
    return catalog->defaultCalendar();
}

std::optional<Collection> CollectionService::defaultAddressBook() const
{
    const auto catalog = catalogSnapshot();
    return catalog->defaultAddressBook();
}

std::optional<Collection> CollectionService::calendarForRead(const QString &collectionId) const
{
    const auto catalog = catalogSnapshot();
    return catalog->calendar(collectionId);
}

std::optional<Collection> CollectionService::addressBookForRead(const QString &collectionId) const
{
    const auto catalog = catalogSnapshot();
    return catalog->addressBook(collectionId);
}

std::optional<Collection> CollectionService::calendarForWrite(const QString &collectionId) const
{
    const auto currentCatalog = catalogSnapshot();
    const std::optional<Collection> collection =
        collectionId.isEmpty() ? currentCatalog->defaultCalendar() : currentCatalog->calendar(collectionId);
    return collection && collection->isWritable() ? collection : std::nullopt;
}

std::optional<Collection> CollectionService::addressBookForWrite(const QString &collectionId) const
{
    const auto currentCatalog = catalogSnapshot();
    const std::optional<Collection> collection =
        collectionId.isEmpty() ? currentCatalog->defaultAddressBook() : currentCatalog->addressBook(collectionId);
    return collection && collection->isWritable() ? collection : std::nullopt;
}

StorageStatus CollectionService::calendarWriteFailureStatus(const QString &collectionId) const
{
    const auto currentCatalog = catalogSnapshot();
    const std::optional<Collection> configuredCollection =
        collectionId.isEmpty() ? currentCatalog->defaultCalendar() : currentCatalog->calendar(collectionId);
    return configuredCollection ? StorageStatus::ReadOnly : StorageStatus::NotFound;
}

StorageStatus CollectionService::addressBookWriteFailureStatus(const QString &collectionId) const
{
    const auto currentCatalog = catalogSnapshot();
    const std::optional<Collection> configuredCollection =
        collectionId.isEmpty() ? currentCatalog->defaultAddressBook() : currentCatalog->addressBook(collectionId);
    return configuredCollection ? StorageStatus::ReadOnly : StorageStatus::NotFound;
}

bool CollectionService::isCalendarWritable(const QString &collectionId) const
{
    return calendarForWrite(collectionId).has_value();
}

bool CollectionService::isAddressBookWritable(const QString &collectionId) const
{
    return addressBookForWrite(collectionId).has_value();
}

bool CollectionService::isMetadataWritable(CollectionKind kind, const QString &collectionId) const
{
    const auto catalog = catalogSnapshot();
    const std::optional<Collection> collection =
        kind == CollectionKind::Calendar ? catalog->calendar(collectionId) : catalog->addressBook(collectionId);
    return collection && collection->discovered && collection->isWritable() &&
           VdirItemRepository(*collection, m_vdirIo).isValid();
}

StorageStatus CollectionService::updateMetadata(CollectionKind kind,
                                                const QString &collectionId,
                                                const QString &displayName,
                                                const QString &color) const
{
    if (displayName.trimmed().isEmpty() || color.isEmpty())
    {
        return StorageStatus::InvalidHref;
    }

    const auto catalog = catalogSnapshot();
    const std::optional<Collection> collection =
        kind == CollectionKind::Calendar ? catalog->calendar(collectionId) : catalog->addressBook(collectionId);
    if (!collection)
    {
        return StorageStatus::NotFound;
    }
    if (!collection->discovered)
    {
        return StorageStatus::Unsupported;
    }
    if (!collection->isWritable())
    {
        return StorageStatus::ReadOnly;
    }

    const VdirItemRepository repository(*collection, m_vdirIo);
    if (!repository.isValid())
    {
        return StorageStatus::IoError;
    }
    const StorageStatus displayNameStatus =
        repository.writeMetadata(QStringLiteral("displayname"), displayName.trimmed());
    if (displayNameStatus != StorageStatus::Ok)
    {
        return displayNameStatus;
    }
    return repository.writeMetadata(QStringLiteral("color"), color);
}

QFuture<StorageStatus> CollectionService::updateMetadataAsync(CollectionKind kind,
                                                              const QString &collectionId,
                                                              const QString &displayName,
                                                              const QString &color) const
{
    if (displayName.trimmed().isEmpty() || color.isEmpty())
    {
        return CalendarIoUtils::completedFuture(StorageStatus::InvalidHref);
    }

    const auto catalog = catalogSnapshot();
    const std::optional<Collection> collection =
        kind == CollectionKind::Calendar ? catalog->calendar(collectionId) : catalog->addressBook(collectionId);
    if (!collection)
    {
        return CalendarIoUtils::completedFuture(StorageStatus::NotFound);
    }
    if (!collection->discovered)
    {
        return CalendarIoUtils::completedFuture(StorageStatus::Unsupported);
    }
    if (!collection->isWritable())
    {
        return CalendarIoUtils::completedFuture(StorageStatus::ReadOnly);
    }

    const VdirPath path = VdirPath::fromCollection(*collection);
    if (!path.isValid())
    {
        return CalendarIoUtils::completedFuture(StorageStatus::IoError);
    }

    return m_vdirIo.submit(path,
                           QStringLiteral("metadata write"),
                           StorageStatus::IoError,
                           [this, kind, collectionId, displayName, color] {
                               return updateMetadata(kind, collectionId, displayName, color);
                           });
}
