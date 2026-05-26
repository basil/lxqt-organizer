#ifndef CALENDARMOVER_H
#define CALENDARMOVER_H

#include "calendaritemstore.h"
#include "storagelog.h"

#include <QDebug>
#include <QString>

#include <optional>
#include <utility>

namespace CalendarMover {

template <typename MoveResult, typename Snapshot, typename SourceItem, typename SuccessMapper>
MoveResult moveObject(CalendarItemStore &calendarItems,
                      const SourceItem &source,
                      const StorageRef &sourceStorage,
                      const std::optional<Collection> &destinationCollection,
                      CalendarObject inserted,
                      const Snapshot &fallbackSnapshot,
                      const QString &removeFailureMessage,
                      const QString &rollbackFailureMessage,
                      SuccessMapper &&successMapper)
{
    const StorageResult<CalendarObject> createResult = calendarItems.addObject(inserted);
    if (!createResult.isOk())
    {
        MoveResult result;
        result.snapshot = fallbackSnapshot;
        result.move =
            MoveOutcome::destinationCreateFailed(createResult.status, sourceStorage, createResult.snapshot.storage);
        return result;
    }
    inserted = createResult.snapshot;

    MoveResult result;
    result.snapshot = fallbackSnapshot;
    result.move = calendarItems.commitCrossCollectionMove(source, destinationCollection, inserted.storage);
    if (result.move.sourceRemoveStatus() != StorageStatus::Ok)
    {
        qWarning(storageLog) << removeFailureMessage << storageRefDescription(result.move.sourceStorage())
                             << storageStatusName(result.move.sourceRemoveStatus());
    }
    if (result.move.rollbackFailed())
    {
        qWarning(storageLog) << rollbackFailureMessage << storageRefDescription(result.move.destinationStorage())
                             << storageStatusName(result.move.rollbackStatus().value_or(StorageStatus::IoError));
    }
    if (result.move.succeededAndCleanedUp())
    {
        result.snapshot = std::forward<SuccessMapper>(successMapper)(inserted);
    }
    return result;
}

} // namespace CalendarMover

#endif // CALENDARMOVER_H
