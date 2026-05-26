#include "storageerrormessages.h"

#include <QObject>

namespace StorageErrorMessages {

QString storageFailureDetail(StorageStatus status)
{
    switch (status)
    {
    case StorageStatus::Ok:
        return QString();
    case StorageStatus::InvalidHref:
        return QObject::tr("The storage item name is invalid.", "StorageErrorMessages");
    case StorageStatus::NotFound:
        return QObject::tr("The item no longer exists in its collection.", "StorageErrorMessages");
    case StorageStatus::ReadOnly:
        return QObject::tr("The collection is read-only or unavailable.", "StorageErrorMessages");
    case StorageStatus::Conflict:
        return QObject::tr("The file was changed by another process.", "StorageErrorMessages");
    case StorageStatus::ParseError:
        return QObject::tr("The file could not be parsed.", "StorageErrorMessages");
    case StorageStatus::Unsupported:
        return QObject::tr("The item uses an unsupported format.", "StorageErrorMessages");
    case StorageStatus::IoError:
        return QObject::tr("The file could not be read or written.", "StorageErrorMessages");
    }
    return QObject::tr("The file could not be read or written.", "StorageErrorMessages");
}

QString operationFailureMessage(const QString &operation, const QString &item, StorageStatus status)
{
    const QString detail = storageFailureDetail(status);
    if (detail.isEmpty())
    {
        return QObject::tr("Could not %1 %2.", "StorageErrorMessages").arg(operation, item);
    }
    return QObject::tr("Could not %1 %2. %3", "StorageErrorMessages").arg(operation, item, detail);
}

QString moveFailureMessage(const QString &item, const MoveOutcome &result)
{
    switch (result.status())
    {
    case MoveStatus::Ok:
        return QString();
    case MoveStatus::SameCollectionFailed:
        return operationFailureMessage(QObject::tr("save", "StorageErrorMessages"), item, result.storageStatus());
    case MoveStatus::DestinationCreateFailed:
        return QObject::tr("Could not save %1 in the destination collection. %2", "StorageErrorMessages")
            .arg(item, storageFailureDetail(result.destinationCreateStatus()));
    case MoveStatus::SourceRemoveFailed: {
        QString message =
            QObject::tr("Could not remove the original %1 after copying it to the destination collection. %2",
                        "StorageErrorMessages")
                .arg(item, storageFailureDetail(result.sourceRemoveStatus()));
        if (result.destinationCleanupSucceeded())
        {
            message += QLatin1Char(' ');
            message += QObject::tr("The destination copy was removed.", "StorageErrorMessages");
        }
        else if (result.destinationCleanupAttempted())
        {
            message += QLatin1Char(' ');
            message += QObject::tr("The destination copy could not be removed. %1", "StorageErrorMessages")
                           .arg(storageFailureDetail(result.rollbackStatus().value_or(StorageStatus::IoError)));
        }
        return message;
    }
    case MoveStatus::RollbackFailed:
        return QObject::tr("Could not remove the original %1 after copying it to the destination collection. %2 The "
                           "destination copy could not be removed. %3",
                           "StorageErrorMessages")
            .arg(item,
                 storageFailureDetail(result.sourceRemoveStatus()),
                 storageFailureDetail(result.rollbackStatus().value_or(StorageStatus::IoError)));
    }
    return operationFailureMessage(QObject::tr("save", "StorageErrorMessages"), item, result.storageStatus());
}

QString eventSaveFailureMessage(const QString &item, const MoveOutcome &result)
{
    return moveFailureMessage(item, result);
}

} // namespace StorageErrorMessages
