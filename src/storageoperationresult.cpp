#include "storageoperationresult.h"

const char *storageStatusName(StorageStatus status)
{
    switch (status)
    {
    case StorageStatus::Ok:
        return "ok";
    case StorageStatus::InvalidHref:
        return "invalid href";
    case StorageStatus::NotFound:
        return "not found";
    case StorageStatus::ReadOnly:
        return "read-only";
    case StorageStatus::Conflict:
        return "conflict";
    case StorageStatus::ParseError:
        return "parse error";
    case StorageStatus::Unsupported:
        return "unsupported";
    case StorageStatus::IoError:
        return "I/O error";
    }
    return "unknown";
}

const char *moveStatusName(MoveStatus status)
{
    switch (status)
    {
    case MoveStatus::Ok:
        return "ok";
    case MoveStatus::SameCollectionFailed:
        return "same collection failed";
    case MoveStatus::DestinationCreateFailed:
        return "destination create failed";
    case MoveStatus::SourceRemoveFailed:
        return "source remove failed";
    case MoveStatus::RollbackFailed:
        return "rollback failed";
    }
    return "unknown";
}

QString storageRefDescription(const StorageRef &storage)
{
    const QString collection =
        storage.collectionId.isEmpty() ? QStringLiteral("<unknown collection>") : storage.collectionId;
    const QString href = storage.href.isEmpty() ? QStringLiteral("<unknown href>") : storage.href;
    return collection + QLatin1Char('/') + href;
}
