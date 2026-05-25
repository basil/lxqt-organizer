#ifndef ADDRESSBOOKREPOSITORY_H
#define ADDRESSBOOKREPOSITORY_H

#include "contactsnapshot.h"
#include "collectiontypes.h"
#include "storageoperationresult.h"
#include "vcard.h"
#include "vdiritemrepository.h"

#include <QList>
#include <QString>

#include <KContacts/Addressee>

// @thread vdir-worker; repository state is owned by the path scheduler.
class AddressBookRepository
{
public:
    using ReadResult = ::ReadResult<ContactSnapshot>;
    struct ObjectIndexEntry
    {
        StorageRef ref;
        QString uid;
    };

    explicit AddressBookRepository(const Collection &collection, const VdirIoScheduler &vdirIo);

    const Collection &collection() const;
    bool isValid() const;
    QList<ObjectIndexEntry> objectIndex() const;
    StorageStatus
    checkCurrentItem(const QString &href, const QString &expectedEtag, StorageRef *storage = nullptr) const;
    ReadResult readCurrentObject(const QString &href, const QString &expectedEtag) const;
    QList<ReadResult> readObjects() const;
    StorageStatus remove(const StorageRef &storage) const;
    StorageResult<ContactSnapshot> addObject(ContactSnapshot object) const;
    StorageResult<ContactSnapshot> replaceObject(ContactSnapshot object) const;

private:
    QString hrefForUid(const QString &uid) const;
    StorageStatus create(const QString &href, const QString &text, QString *etag = nullptr) const;
    StorageStatus
    replace(const QString &href, const QString &text, const QString &expectedEtag, QString *newEtag = nullptr) const;
    StorageStatus createContact(const QString &href,
                                const KContacts::Addressee &addressee,
                                QString *etag,
                                KContacts::Addressee *parsedAddressee) const;
    StorageStatus replaceContact(const QString &href,
                                 const KContacts::Addressee &addressee,
                                 const QString &expectedEtag,
                                 QString *newEtag,
                                 KContacts::Addressee *parsedAddressee) const;
    VdirItemRepository m_items;
};

#endif // ADDRESSBOOKREPOSITORY_H
