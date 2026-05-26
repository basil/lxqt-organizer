#ifndef CALENDAROBJECTREPOSITORY_H
#define CALENDAROBJECTREPOSITORY_H

#include "calendarsnapshot.h"
#include "collectiontypes.h"
#include "storageresult.h"
#include "icalcodec.h"
#include "vdiritemrepository.h"

#include <QList>
#include <QString>

#include <KCalendarCore/MemoryCalendar>

// @thread vdir-worker; repository state is owned by the path scheduler.
class CalendarObjectRepository
{
public:
    using ReadResult = ::ReadResult<CalendarObject>;
    struct ObjectIndexEntry
    {
        StorageRef ref;
        QString uid;
    };

    explicit CalendarObjectRepository(const Collection &collection, const VdirIoScheduler &vdirIo);

    Collection collection() const;
    void updateCollection(const Collection &collection);
    bool isValid() const;
    QList<ObjectIndexEntry> objectIndex() const;
    StorageStatus
    checkCurrentItem(const QString &href, const QString &expectedEtag, StorageRef *storage = nullptr) const;
    ReadResult readCurrentObject(const QString &href, const QString &expectedEtag) const;
    QList<ReadResult> readObjects() const;
    StorageStatus remove(const StorageRef &storage) const;
    StorageResult<CalendarObject> addObject(CalendarObject object) const;
    StorageResult<CalendarObject> replaceObject(CalendarObject object) const;

private:
    QString hrefForUid(const QString &uid) const;
    StorageStatus create(const QString &href, const QString &text, QString *etag = nullptr) const;
    StorageStatus
    replace(const QString &href, const QString &text, const QString &expectedEtag, QString *newEtag = nullptr) const;
    StorageResult<CalendarObject> createCalendar(const QString &href, CalendarObject object) const;
    StorageResult<CalendarObject>
    replaceCalendar(const QString &href, CalendarObject object, const QString &expectedEtag) const;
    VdirItemRepository m_items;
};

#endif // CALENDAROBJECTREPOSITORY_H
