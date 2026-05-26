#ifndef STORAGEERRORMESSAGES_H
#define STORAGEERRORMESSAGES_H

#include "storageresult.h"

#include <QString>

namespace StorageErrorMessages {

QString storageFailureDetail(StorageStatus status);
QString operationFailureMessage(const QString &operation, const QString &item, StorageStatus status);
QString moveFailureMessage(const QString &item, const MoveOutcome &result);
QString eventSaveFailureMessage(const QString &item, const MoveOutcome &result);

} // namespace StorageErrorMessages

#endif // STORAGEERRORMESSAGES_H
