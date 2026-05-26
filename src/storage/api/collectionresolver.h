#ifndef COLLECTIONRESOLVER_H
#define COLLECTIONRESOLVER_H

#include "collectiontypes.h"
#include "storageresult.h"

#include <QString>

#include <optional>

class CollectionResolver
{
public:
    virtual ~CollectionResolver() = default;

    virtual std::optional<Collection> calendarForRead(const QString &collectionId) const = 0;
    virtual std::optional<Collection> addressBookForRead(const QString &collectionId) const = 0;
    virtual std::optional<Collection> calendarForWrite(const QString &collectionId) const = 0;
    virtual std::optional<Collection> addressBookForWrite(const QString &collectionId) const = 0;
    virtual StorageStatus calendarWriteFailureStatus(const QString &collectionId) const = 0;
    virtual StorageStatus addressBookWriteFailureStatus(const QString &collectionId) const = 0;
};

#endif // COLLECTIONRESOLVER_H
