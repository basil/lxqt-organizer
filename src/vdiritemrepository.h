#ifndef VDIRITEMREPOSITORY_H
#define VDIRITEMREPOSITORY_H

#include "collectiontypes.h"
#include "itemidentity.h"
#include "storageoperationresult.h"
#include "vdir.h"

#include <QList>
#include <QString>

#include <memory>

class VdirIoScheduler;
class AddressBookRepository;
class CalendarObjectRepository;

// @thread vdir-worker; public methods must be entered through VdirIoScheduler.
// Intentionally outlives Collection reload through ItemStore shared_ptr caches;
// do not capture &collection outside this object.
class VdirItemRepository
{
public:
    struct ItemState
    {
        QString href;
        QString etag;
    };

    explicit VdirItemRepository(const Collection &collection, const VdirIoScheduler &vdirIo);

    const Collection &collection() const;
    CollectionSummary collectionSummary(bool ignoresAlarms) const;
    bool isValid() const;
    StorageStatus writeMetadata(const QString &name, const QString &value) const;
    QList<ItemState> itemStates() const;
    StorageStatus
    checkCurrentItem(const QString &href, const QString &expectedEtag, StorageRef *storage = nullptr) const;
    StorageStatus remove(const StorageRef &storage) const;

    QString hrefForUid(const QString &uid) const;
    StorageStatus create(const QString &href, const QString &text, QString *etag = nullptr) const;
    StorageStatus
    replace(const QString &href, const QString &text, const QString &expectedEtag, QString *newEtag = nullptr) const;

private:
    friend class AddressBookRepository;
    friend class CalendarObjectRepository;

    struct ReadItemResult
    {
        Vdir::ReadItem item;
        StorageRef storage;
        StorageStatus status = StorageStatus::NotFound;

        bool isOk() const { return status == StorageStatus::Ok && item.isValid(); }
    };

    ReadItemResult readCurrentItem(const QString &href, const QString &expectedEtag) const;
    StorageStatus remove(const QString &href, const QString &expectedEtag) const;

    Collection m_collection;
    std::unique_ptr<Vdir> m_vdir;
    const VdirIoScheduler &m_vdirIo;
};

#endif // VDIRITEMREPOSITORY_H
