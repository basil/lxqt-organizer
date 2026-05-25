#ifndef CONTACTSERVICE_H
#define CONTACTSERVICE_H

#include "collectionservice.h"
#include "contactsnapshot.h"
#include "itemidentity.h"
#include "storageoperationresult.h"

#include <QList>
#include <QFuture>
#include <QSet>
#include <QString>

#include <memory>

class AddressBookRepository;
class VdirIoScheduler;

// @thread any-thread; caches live behind store mutexes and writes use VdirIoScheduler.
class ContactService
{
public:
    using ContactSaveResult = StorageResult<ContactSnapshot>;
    using ContactMoveResult = StorageMoveResult<ContactSnapshot>;

    explicit ContactService(const CollectionService &collections, const VdirIoScheduler &vdirIo);
    ~ContactService();

    ContactSaveResult addContact(const ContactSnapshot &contact, const QString &collectionId = QString()) const;
    ContactSaveResult updateContact(const ContactSnapshot &contact) const;
    ContactMoveResult moveContact(const ContactSnapshot &contact, const QString &destinationCollectionId) const;
    QList<ContactSnapshot> contactSnapshots(QList<ReadFailure> *readFailures = nullptr) const;
    QList<Collection> addressBookCollections() const;
    StorageStatus removeContact(const StorageRef &storage) const;
    StorageStatus removeContact(const ContactSnapshot &contact) const;
    // Async methods submit storage work directly to VdirIoScheduler.
    QFuture<ContactSaveResult> addContactAsync(const ContactSnapshot &contact,
                                               const QString &collectionId = QString()) const;
    QFuture<ContactSaveResult> updateContactAsync(const ContactSnapshot &contact) const;
    QFuture<ContactMoveResult> moveContactAsync(const ContactSnapshot &contact,
                                                const QString &destinationCollectionId) const;
    QFuture<StorageStatus> removeContactAsync(const StorageRef &storage) const;
    QFuture<StorageStatus> removeContactAsync(const ContactSnapshot &contact) const;
    ImportResult importContacts(const QList<ContactSnapshot> &contacts, const QString &collectionId) const;
    QFuture<ImportResult> importContactsAsync(const QList<ContactSnapshot> &contacts,
                                              const QString &collectionId) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;
    void retainRepositoriesForCollections(const QList<Collection> &collections) const;

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // CONTACTSERVICE_H
