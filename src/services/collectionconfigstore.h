#ifndef COLLECTIONCONFIGSTORE_H
#define COLLECTIONCONFIGSTORE_H

#include "collectiontypes.h"
#include "storageresult.h"

#include <QList>
#include <QString>
#include <QStringList>

class VdirIoScheduler;

class CollectionConfigStore
{
public:
    struct LoadedConfig
    {
        QList<CollectionSource> calendarSources;
        QList<CollectionSource> addressBookSources;
        QString defaultCalendarId;
        QString defaultCalendarPath;
        QString defaultAddressBookId;
        QString defaultAddressBookPath;
        QStringList status;
    };

    bool load(LoadedConfig *config) const;

    static CollectionSaveResult saveConfiguredSources(const VdirIoScheduler &vdirIo,
                                                      const QList<CollectionSource> &calendarSources,
                                                      const QList<CollectionSource> &addressBookSources,
                                                      const QString &defaultCalendarId,
                                                      const QString &defaultCalendarPath,
                                                      const QString &defaultAddressBookId,
                                                      const QString &defaultAddressBookPath);

private:
    StorageStatus setupFirstLaunch(QStringList *status) const;
    bool loadSettings(LoadedConfig *config) const;
};

#endif // COLLECTIONCONFIGSTORE_H
