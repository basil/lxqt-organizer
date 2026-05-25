#include "contactcontroller.h"

ContactController::ContactController(const CollectionService &collections, const ContactService &contacts)
    : m_collections(collections)
    , m_contacts(contacts)
{}

const CollectionService &ContactController::collections() const
{
    return m_collections;
}

const ContactService &ContactController::contacts() const
{
    return m_contacts;
}

QList<ContactSnapshot> ContactController::contactSnapshots(QList<ReadFailure> *readFailures) const
{
    return m_contacts.contactSnapshots(readFailures);
}

QFuture<ContactService::ContactSaveResult> ContactController::addContactAsync(const ContactSnapshot &contact,
                                                                              const QString &collectionId) const
{
    return m_contacts.addContactAsync(contact, collectionId);
}

QFuture<ContactService::ContactSaveResult> ContactController::updateContactAsync(const ContactSnapshot &contact) const
{
    return m_contacts.updateContactAsync(contact);
}

QFuture<ContactService::ContactMoveResult>
ContactController::moveContactAsync(const ContactSnapshot &contact, const QString &destinationCollectionId) const
{
    return m_contacts.moveContactAsync(contact, destinationCollectionId);
}

QFuture<StorageStatus> ContactController::removeContactAsync(const ContactSnapshot &contact) const
{
    return m_contacts.removeContactAsync(contact);
}

QFuture<ImportResult> ContactController::importContactsAsync(const QList<ContactSnapshot> &contacts,
                                                             const QString &collectionId) const
{
    return m_contacts.importContactsAsync(contacts, collectionId);
}
