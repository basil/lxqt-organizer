#ifndef CONTACTCONTROLLER_H
#define CONTACTCONTROLLER_H

#include "collectionservice.h"
#include "contactservice.h"

class ContactController
{
public:
    ContactController(const CollectionService &collections, const ContactService &contacts);

    const CollectionService &collections() const;
    const ContactService &contacts() const;
    QList<ContactSnapshot> contactSnapshots(QList<ReadFailure> *readFailures = nullptr) const;
    // Async methods return worker-thread work; callers must use QFutureWatcher
    // or another queued UI-thread handoff before touching widgets.
    QFuture<ContactService::ContactSaveResult> addContactAsync(const ContactSnapshot &contact,
                                                               const QString &collectionId = QString()) const;
    QFuture<ContactService::ContactSaveResult> updateContactAsync(const ContactSnapshot &contact) const;
    QFuture<ContactService::ContactMoveResult> moveContactAsync(const ContactSnapshot &contact,
                                                                const QString &destinationCollectionId) const;
    QFuture<StorageStatus> removeContactAsync(const ContactSnapshot &contact) const;
    QFuture<ImportResult> importContactsAsync(const QList<ContactSnapshot> &contacts,
                                              const QString &collectionId) const;

private:
    const CollectionService &m_collections;
    const ContactService &m_contacts;
};

#endif // CONTACTCONTROLLER_H
