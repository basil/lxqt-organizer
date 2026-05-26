#ifndef ITEMSTORE_H
#define ITEMSTORE_H

#include "collectionresolver.h"
#include "storageresult.h"

#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>

#include <memory>
#include <optional>

class VdirIoScheduler;

// @thread any-thread-with-mutex; repository cache mutations are mutex-protected,
// repository calls are serialized by VdirIoScheduler.
template <typename Repository, CollectionKind Kind> class ItemStore
{
    struct CacheKey
    {
        QString collectionId;
        QString canonicalPath;

        bool operator==(const CacheKey &other) const
        {
            return collectionId == other.collectionId && canonicalPath == other.canonicalPath;
        }

        friend size_t qHash(const CacheKey &key, size_t seed = 0)
        {
            seed = qHash(key.collectionId, seed);
            return qHash(key.canonicalPath, seed);
        }
    };

    static CacheKey cacheKeyForCollection(const Collection &collection)
    {
        return {collection.id, collection.canonicalPath.isEmpty() ? collection.path : collection.canonicalPath};
    }

public:
    struct CheckedItem
    {
        std::optional<Collection> collection;
        StorageRef storage;
        StorageStatus status = StorageStatus::IoError;

        bool isValid() const { return status == StorageStatus::Ok && collection.has_value() && storage.isValid(); }
    };

    explicit ItemStore(const CollectionResolver &collections, const VdirIoScheduler &vdirIo)
        : m_collections(collections)
        , m_vdirIo(vdirIo)
    {}

    std::optional<Collection> collectionForRead(const QString &collectionId) const
    {
        if constexpr (Kind == CollectionKind::Calendar)
        {
            return m_collections.calendarForRead(collectionId);
        }
        else
        {
            return m_collections.addressBookForRead(collectionId);
        }
    }

    std::optional<Collection> collectionForWrite(const QString &collectionId) const
    {
        if constexpr (Kind == CollectionKind::Calendar)
        {
            return m_collections.calendarForWrite(collectionId);
        }
        else
        {
            return m_collections.addressBookForWrite(collectionId);
        }
    }

    StorageStatus writeFailureStatus(const QString &collectionId) const
    {
        if constexpr (Kind == CollectionKind::Calendar)
        {
            return m_collections.calendarWriteFailureStatus(collectionId);
        }
        else
        {
            return m_collections.addressBookWriteFailureStatus(collectionId);
        }
    }

    const VdirIoScheduler &vdirIo() const { return m_vdirIo; }

    std::shared_ptr<Repository> repositoryForCollection(const Collection &collection) const
    {
        const CacheKey key = cacheKeyForCollection(collection);
        QMutexLocker locker(&m_repositoriesMutex);
        // Keep repositories shared so workers that started before a catalog
        // reload can finish against the vdir/cache instance they validated.
        const auto cached = m_repositories.constFind(key);
        if (cached != m_repositories.constEnd())
        {
            (*cached)->updateCollection(collection);
            return *cached;
        }

        const std::shared_ptr<Repository> repository = std::make_shared<Repository>(collection, m_vdirIo);
        m_repositories.insert(key, repository);
        return repository;
    }

    CheckedItem checkedItemForWrite(const QString &collectionId, const QString &href, const QString &etag) const
    {
        CheckedItem checked;
        if (href.isEmpty())
        {
            checked.status = StorageStatus::Unsupported;
            return checked;
        }
        if (etag.isEmpty())
        {
            checked.status = StorageStatus::Conflict;
            return checked;
        }

        const std::optional<Collection> readCollection = collectionForRead(collectionId);
        if (!readCollection)
        {
            checked.status = StorageStatus::NotFound;
            return checked;
        }

        const std::shared_ptr<Repository> readRepository = repositoryForCollection(*readCollection);
        if (!readRepository->isValid())
        {
            checked.status = StorageStatus::IoError;
            return checked;
        }

        StorageRef currentStorage;
        const StorageStatus checkStatus = readRepository->checkCurrentItem(href, etag, &currentStorage);
        if (checkStatus != StorageStatus::Ok)
        {
            checked.status = checkStatus;
            return checked;
        }

        const std::optional<Collection> writeCollection = collectionForWrite(collectionId);
        if (!writeCollection)
        {
            checked.status = writeFailureStatus(collectionId);
            return checked;
        }
        if (!repositoryForCollection(*writeCollection)->isValid())
        {
            checked.status = StorageStatus::IoError;
            return checked;
        }

        checked.collection = writeCollection;
        checked.storage = StorageRef{writeCollection->id, currentStorage.href, currentStorage.etag};
        checked.status = StorageStatus::Ok;
        return checked;
    }

    StorageStatus removeCheckedItem(const CheckedItem &checked) const
    {
        if (!checked.isValid())
        {
            return checked.status;
        }

        return repositoryForCollection(*checked.collection)->remove(checked.storage);
    }

    StorageStatus rollbackInsertedItem(const std::optional<Collection> &collection, const StorageRef &inserted) const
    {
        if (!collection)
        {
            return StorageStatus::NotFound;
        }

        return repositoryForCollection(*collection)->remove(inserted);
    }

    MoveOutcome commitCrossCollectionMove(const CheckedItem &source,
                                          const std::optional<Collection> &destinationCollection,
                                          const StorageRef &inserted) const
    {
        const StorageStatus sourceRemoveStatus = removeCheckedItem(source);
        if (sourceRemoveStatus == StorageStatus::Ok)
        {
            return MoveOutcome::crossCollection(source.storage, inserted, sourceRemoveStatus);
        }

        return MoveOutcome::crossCollection(
            source.storage, inserted, sourceRemoveStatus, true, rollbackInsertedItem(destinationCollection, inserted));
    }

    void clearCache() const
    {
        QMutexLocker locker(&m_repositoriesMutex);
        m_repositories.clear();
    }

    void clearCacheForCollections(const QSet<QString> &collectionIds) const
    {
        if (collectionIds.isEmpty())
        {
            return;
        }

        QMutexLocker locker(&m_repositoriesMutex);
        for (auto it = m_repositories.begin(); it != m_repositories.end();)
        {
            if (collectionIds.contains(it.key().collectionId))
            {
                it = m_repositories.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    void retainRepositoriesForCollections(const QList<Collection> &collections) const
    {
        QHash<CacheKey, Collection> current;
        for (const Collection &collection : collections)
        {
            current.insert(cacheKeyForCollection(collection), collection);
        }

        QMutexLocker locker(&m_repositoriesMutex);
        for (auto it = m_repositories.begin(); it != m_repositories.end();)
        {
            const auto collectionIt = current.constFind(it.key());
            if (collectionIt == current.constEnd())
            {
                it = m_repositories.erase(it);
            }
            else
            {
                (*it)->updateCollection(collectionIt.value());
                ++it;
            }
        }
    }

private:
    const CollectionResolver &m_collections;
    const VdirIoScheduler &m_vdirIo;
    // Leaf cache mutex: must not call out while held.
    mutable QHash<CacheKey, std::shared_ptr<Repository>> m_repositories;
    mutable QMutex m_repositoriesMutex;
};

#endif // ITEMSTORE_H
