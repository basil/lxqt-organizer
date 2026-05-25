#ifndef ITEMIDENTITY_H
#define ITEMIDENTITY_H

#include <QHash>
#include <QString>

struct StorageRef
{
    QString collectionId;
    QString href;
    QString etag;

    bool isValid() const { return !collectionId.isEmpty() && !href.isEmpty() && !etag.isEmpty(); }
};

struct ItemKey
{
    QString collectionId;
    QString href;

    bool isValid() const { return !collectionId.isEmpty() && !href.isEmpty(); }
};

inline bool operator==(const StorageRef &left, const StorageRef &right)
{
    return left.collectionId == right.collectionId && left.href == right.href && left.etag == right.etag;
}

inline bool operator==(const ItemKey &left, const ItemKey &right)
{
    return left.collectionId == right.collectionId && left.href == right.href;
}

inline ItemKey itemKeyForStorage(const StorageRef &storage)
{
    return ItemKey{storage.collectionId, storage.href};
}

inline size_t qHash(const StorageRef &storage, size_t seed = 0)
{
    seed = qHash(storage.collectionId.toUtf8(), seed);
    seed = qHash(storage.href.toUtf8(), seed);
    return qHash(storage.etag.toUtf8(), seed);
}

inline size_t qHash(const ItemKey &key, size_t seed = 0)
{
    seed = qHash(key.collectionId.toUtf8(), seed);
    return qHash(key.href.toUtf8(), seed);
}

struct CollectionSummary
{
    QString id;
    QString displayName;
    QString color;
    bool ignoresAlarms = false;
};

#endif // ITEMIDENTITY_H
