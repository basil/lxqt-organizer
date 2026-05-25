#include "contactservice.h"

#include "addressbookrepository.h"
#include "itemstore.h"
#include "vdirioscheduler.h"

#include <QDebug>
#include <QLoggingCategory>
#include <QPromise>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace {

Q_LOGGING_CATEGORY(storageLog, "lxqt.organizer.storage")

using ContactItemStore = ItemStore<AddressBookRepository, CollectionKind::AddressBook>;
using CheckedItem = ContactItemStore::CheckedItem;

ReadFailure readFailureForContactItem(const QString &collectionId, const AddressBookRepository::ReadResult &readResult)
{
    StorageRef storage = readResult.object.storage;
    if (storage.collectionId.isEmpty())
    {
        storage.collectionId = collectionId;
    }
    return ReadFailure{storage, readResult.status};
}

VdirPath ioPathForCollection(const std::optional<Collection> &collection)
{
    if (!collection)
    {
        return VdirPath::fromCanonicalPath(QString());
    }
    return VdirPath::fromCanonicalPath(collection->canonicalPath.isEmpty() ? collection->path : collection->canonicalPath);
}

VdirPath firstIoPathInLockOrder(const QList<std::optional<Collection>> &collections)
{
    QStringList paths;
    for (const std::optional<Collection> &collection : collections)
    {
        const QString path = ioPathForCollection(collection).path();
        if (!path.isEmpty())
        {
            paths.append(path);
        }
    }
    std::sort(paths.begin(), paths.end());
    return VdirPath::fromCanonicalPath(paths.isEmpty() ? QString() : paths.constFirst());
}

template <typename Result> QFuture<Result> completedFuture(Result result)
{
    QPromise<Result> promise;
    QFuture<Result> future = promise.future();
    promise.start();
    promise.addResult(std::move(result));
    promise.finish();
    return future;
}

ContactService::ContactSaveResult contactSaveIoFailure()
{
    ContactService::ContactSaveResult result;
    result.status = StorageStatus::IoError;
    return result;
}

ContactService::ContactSaveResult contactSaveFailure(StorageStatus status, const ContactSnapshot &contact)
{
    ContactService::ContactSaveResult result;
    result.status = status;
    result.snapshot = contact;
    return result;
}

ContactService::ContactMoveResult contactMoveIoFailure()
{
    ContactService::ContactMoveResult result;
    result.move = MoveOutcome::preconditionFailed(StorageStatus::IoError, {}, {});
    return result;
}

ContactService::ContactMoveResult contactMoveFailure(StorageStatus status,
                                                     const ContactSnapshot &contact,
                                                     const QString &destinationCollectionId)
{
    ContactService::ContactMoveResult result;
    result.snapshot = contact;
    StorageRef destination;
    destination.collectionId = destinationCollectionId;
    result.move = MoveOutcome::preconditionFailed(status, contact.storage, destination);
    return result;
}

ImportResult importIoFailure()
{
    ImportResult result;
    result.recordFailure(StorageStatus::IoError);
    return result;
}

ImportResult importFailure(StorageStatus status, int count)
{
    ImportResult result;
    for (int i = 0; i < count; ++i)
    {
        result.recordFailure(status);
    }
    return result;
}

} // namespace

class ContactService::Impl
{
public:
    explicit Impl(const CollectionService &collectionService, const VdirIoScheduler &scheduler)
        : collections(collectionService)
        , items(collectionService, scheduler)
    {}

    const CollectionService &collections;
    ContactItemStore items;
};

namespace {

StorageResult<ContactSnapshot> addContactObject(ContactItemStore &items, ContactSnapshot object)
{
    StorageResult<ContactSnapshot> result;
    result.snapshot = object;

    const std::optional<Collection> collection = items.collectionForWrite(object.storage.collectionId);
    if (object.addressee().isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    if (!collection)
    {
        result.status = items.writeFailureStatus(object.storage.collectionId);
        return result;
    }

    const std::shared_ptr<AddressBookRepository> repository = items.repositoryForCollection(*collection);
    if (!repository->isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    result = repository->addObject(object);
    if (!result.isOk())
    {
        qWarning() << "Could not add contact item" << storageStatusName(result.status);
    }
    return result;
}

StorageResult<ContactSnapshot> replaceContactObject(ContactItemStore &items, ContactSnapshot object)
{
    StorageResult<ContactSnapshot> result;
    result.snapshot = object;

    const std::optional<Collection> collection = items.collectionForWrite(object.storage.collectionId);
    if (object.storage.href.isEmpty() || object.addressee().isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    if (!collection)
    {
        result.status = items.writeFailureStatus(object.storage.collectionId);
        return result;
    }

    const std::shared_ptr<AddressBookRepository> repository = items.repositoryForCollection(*collection);
    if (!repository->isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    result = repository->replaceObject(object);
    if (!result.isOk())
    {
        qWarning() << "Could not update contact item" << object.storage.href << storageStatusName(result.status);
    }
    return result;
}

} // namespace

ContactService::ContactService(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_impl(std::make_unique<Impl>(collections, vdirIo))
{}

ContactService::~ContactService() = default;

ContactService::ContactSaveResult ContactService::addContact(const ContactSnapshot &contact,
                                                             const QString &collectionId) const
{
    ContactSaveResult result;
    result.snapshot = contact;
    ContactSnapshot object;
    object.storage.collectionId = collectionId;
    object.uid = contact.uid;
    object.setAddressee(contact.addressee());
    const StorageResult<ContactSnapshot> createResult = addContactObject(m_impl->items, object);
    if (!createResult.isOk())
    {
        result.status = createResult.status;
        return result;
    }
    object = createResult.snapshot;

    result.status = StorageStatus::Ok;
    result.snapshot = ContactSnapshot{object.storage, object.uid, object.addressee()};
    return result;
}

ContactService::ContactSaveResult ContactService::updateContact(const ContactSnapshot &contact) const
{
    ContactSaveResult result;
    result.snapshot = contact;
    const CheckedItem checked =
        m_impl->items.checkedItemForWrite(contact.storage.collectionId, contact.storage.href, contact.storage.etag);
    if (!checked.isValid())
    {
        result.status = checked.status;
        return result;
    }
    if (contact.addressee().isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    ContactSnapshot object;
    object.storage = checked.storage;
    object.uid = contact.uid;
    object.setAddressee(contact.addressee());
    const StorageResult<ContactSnapshot> updateResult = replaceContactObject(m_impl->items, object);
    if (!updateResult.isOk())
    {
        result.status = updateResult.status;
        return result;
    }
    object = updateResult.snapshot;

    result.status = StorageStatus::Ok;
    result.snapshot = ContactSnapshot{object.storage, object.uid, object.addressee()};
    return result;
}

ContactService::ContactMoveResult ContactService::moveContact(const ContactSnapshot &contact,
                                                              const QString &destinationCollectionId) const
{
    if (contact.storage.collectionId == destinationCollectionId)
    {
        const StorageRef sourceStorage = contact.storage;
        const ContactSaveResult updateResult = updateContact(contact);
        ContactMoveResult result;
        result.snapshot = updateResult.snapshot;
        result.move = MoveOutcome::update(UpdateOutcome{
            updateResult.status, sourceStorage, updateResult.isOk() ? updateResult.snapshot.storage : contact.storage});
        return result;
    }
    const auto preconditionFailed = [&contact, &destinationCollectionId](StorageStatus status) {
        ContactMoveResult result;
        result.snapshot = contact;
        StorageRef destination;
        destination.collectionId = destinationCollectionId;
        result.move = MoveOutcome::preconditionFailed(status, contact.storage, destination);
        return result;
    };
    if (contact.addressee().isEmpty())
    {
        return preconditionFailed(StorageStatus::Unsupported);
    }

    const CheckedItem checkedSource =
        m_impl->items.checkedItemForWrite(contact.storage.collectionId, contact.storage.href, contact.storage.etag);
    if (!checkedSource.isValid())
    {
        return preconditionFailed(checkedSource.status);
    }

    const std::optional<Collection> destinationCollection = m_impl->items.collectionForWrite(destinationCollectionId);
    if (!destinationCollection)
    {
        return preconditionFailed(m_impl->items.writeFailureStatus(destinationCollectionId));
    }
    if (!m_impl->items.repositoryForCollection(*destinationCollection)->isValid())
    {
        return preconditionFailed(StorageStatus::IoError);
    }

    ContactSnapshot inserted;
    inserted.storage.collectionId = destinationCollectionId;
    inserted.uid = contact.uid;
    inserted.setAddressee(contact.addressee());
    const StorageResult<ContactSnapshot> createResult = addContactObject(m_impl->items, inserted);
    if (!createResult.isOk())
    {
        ContactMoveResult result;
        result.snapshot = contact;
        result.move = MoveOutcome::destinationCreateFailed(
            createResult.status, checkedSource.storage, createResult.snapshot.storage);
        return result;
    }
    inserted = createResult.snapshot;

    ContactMoveResult result;
    result.snapshot = contact;
    result.move = m_impl->items.commitCrossCollectionMove(checkedSource, destinationCollection, inserted.storage);
    if (result.move.sourceRemoveStatus() != StorageStatus::Ok)
    {
        qWarning() << "Could not remove moved contact item" << storageRefDescription(result.move.sourceStorage())
                   << storageStatusName(result.move.sourceRemoveStatus());
    }
    if (result.move.rollbackFailed())
    {
        qWarning(storageLog) << "Could not roll back moved contact item"
                             << storageRefDescription(result.move.destinationStorage())
                             << storageStatusName(result.move.rollbackStatus().value_or(StorageStatus::IoError));
    }
    if (result.move.succeededAndCleanedUp())
    {
        result.snapshot = ContactSnapshot{inserted.storage, inserted.uid, inserted.addressee()};
    }
    return result;
}

QList<ContactSnapshot> ContactService::contactSnapshots(QList<ReadFailure> *readFailures) const
{
    QList<ContactSnapshot> contactList;
    for (const Collection &collection : m_impl->collections.addressBookList())
    {
        const std::shared_ptr<AddressBookRepository> repository = m_impl->items.repositoryForCollection(collection);
        if (!repository->isValid())
        {
            continue;
        }
        for (const AddressBookRepository::ReadResult &readResult : repository->readObjects())
        {
            if (!readResult.isOk())
            {
                qWarning() << "Skipping contact item" << collection.id << readResult.object.storage.href
                           << storageStatusName(readResult.status);
                if (readFailures)
                {
                    readFailures->append(readFailureForContactItem(collection.id, readResult));
                }
                continue;
            }
            const ContactSnapshot &object = readResult.object;
            contactList.append(ContactSnapshot{object.storage, object.uid, object.addressee()});
        }
    }
    return contactList;
}

QList<Collection> ContactService::addressBookCollections() const
{
    return m_impl->collections.addressBookList();
}

StorageStatus ContactService::removeContact(const ContactSnapshot &contact) const
{
    return removeContact(contact.storage);
}

StorageStatus ContactService::removeContact(const StorageRef &storage) const
{
    const CheckedItem checked = m_impl->items.checkedItemForWrite(storage.collectionId, storage.href, storage.etag);
    if (!checked.isValid())
    {
        return checked.status;
    }

    const StorageStatus removeStatus = m_impl->items.removeCheckedItem(checked);
    if (removeStatus != StorageStatus::Ok)
    {
        qWarning() << "Could not remove contact item" << checked.storage.href << storageStatusName(removeStatus);
        return removeStatus;
    }
    return StorageStatus::Ok;
}

QFuture<ContactService::ContactSaveResult> ContactService::addContactAsync(const ContactSnapshot &contact,
                                                                           const QString &collectionId) const
{
    const VdirIoScheduler &scheduler = m_impl->items.vdirIo();
    if (contact.addressee().isEmpty())
    {
        return completedFuture(contactSaveFailure(StorageStatus::Unsupported, contact));
    }
    const std::optional<Collection> collection = m_impl->collections.addressBookForWrite(collectionId);
    if (!collection)
    {
        return completedFuture(contactSaveFailure(m_impl->items.writeFailureStatus(collectionId), contact));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(contactSaveFailure(StorageStatus::IoError, contact));
    }
    return scheduler.submit(path, QStringLiteral("contact add"), contactSaveIoFailure(), [this, contact, collectionId] {
        return addContact(contact, collectionId);
    });
}

QFuture<ContactService::ContactSaveResult> ContactService::updateContactAsync(const ContactSnapshot &contact) const
{
    const VdirIoScheduler &scheduler = m_impl->items.vdirIo();
    const std::optional<Collection> collection =
        m_impl->collections.addressBookForRead(contact.storage.collectionId);
    if (!collection)
    {
        return completedFuture(contactSaveFailure(StorageStatus::NotFound, contact));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(contactSaveFailure(StorageStatus::IoError, contact));
    }
    return scheduler.submit(
        path, QStringLiteral("contact update"), contactSaveIoFailure(), [this, contact] { return updateContact(contact); });
}

QFuture<ContactService::ContactMoveResult>
ContactService::moveContactAsync(const ContactSnapshot &contact, const QString &destinationCollectionId) const
{
    const VdirIoScheduler &scheduler = m_impl->items.vdirIo();
    const std::optional<Collection> source =
        m_impl->collections.addressBookForRead(contact.storage.collectionId);
    if (!source)
    {
        return completedFuture(contactMoveFailure(StorageStatus::NotFound, contact, destinationCollectionId));
    }

    std::optional<Collection> destination;
    if (contact.storage.collectionId != destinationCollectionId)
    {
        destination = m_impl->collections.addressBookForWrite(destinationCollectionId);
    }
    const VdirPath path = firstIoPathInLockOrder({source, destination});
    if (!path.isValid())
    {
        return completedFuture(contactMoveFailure(StorageStatus::IoError, contact, destinationCollectionId));
    }
    return scheduler.submit(path, QStringLiteral("contact move"), contactMoveIoFailure(), [this, contact, destinationCollectionId] {
        return moveContact(contact, destinationCollectionId);
    });
}

QFuture<StorageStatus> ContactService::removeContactAsync(const StorageRef &storage) const
{
    const VdirIoScheduler &scheduler = m_impl->items.vdirIo();
    const std::optional<Collection> collection = m_impl->collections.addressBookForRead(storage.collectionId);
    if (!collection)
    {
        return completedFuture(StorageStatus::NotFound);
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(StorageStatus::IoError);
    }
    return scheduler.submit(path, QStringLiteral("contact remove"), StorageStatus::IoError, [this, storage] {
        return removeContact(storage);
    });
}

QFuture<StorageStatus> ContactService::removeContactAsync(const ContactSnapshot &contact) const
{
    return removeContactAsync(contact.storage);
}

ImportResult ContactService::importContacts(const QList<ContactSnapshot> &contacts, const QString &collectionId) const
{
    ImportResult result;
    for (const ContactSnapshot &contact : contacts)
    {
        const ContactSaveResult saveResult = addContact(contact, collectionId);
        if (!saveResult.isOk())
        {
            result.recordFailure(saveResult.status);
        }
        else
        {
            ++result.imported;
        }
    }
    return result;
}

QFuture<ImportResult> ContactService::importContactsAsync(const QList<ContactSnapshot> &contacts,
                                                          const QString &collectionId) const
{
    const VdirIoScheduler &scheduler = m_impl->items.vdirIo();
    const std::optional<Collection> collection = m_impl->collections.addressBookForWrite(collectionId);
    if (!collection)
    {
        return completedFuture(importFailure(m_impl->items.writeFailureStatus(collectionId), contacts.size()));
    }
    const VdirPath path = ioPathForCollection(collection);
    if (!path.isValid())
    {
        return completedFuture(importFailure(StorageStatus::IoError, contacts.size()));
    }
    return scheduler.submit(path, QStringLiteral("contact import"), importIoFailure(), [this, contacts, collectionId] {
        return importContacts(contacts, collectionId);
    });
}

void ContactService::clearCache() const
{
    m_impl->items.clearCache();
}

void ContactService::clearCacheForCollections(const QSet<QString> &collectionIds) const
{
    m_impl->items.clearCacheForCollections(collectionIds);
}

void ContactService::retainRepositoriesForCollections(const QList<Collection> &collections) const
{
    m_impl->items.retainRepositoriesForCollections(collections);
}
