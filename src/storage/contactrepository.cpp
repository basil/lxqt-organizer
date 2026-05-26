#include "contactrepository.h"

#include "contactvalidation.h"
#include "vcardcodec.h"
#include "vdiritemrepository.h"

namespace {

StorageStatus
serializeContact(const KContacts::Addressee &addressee, QString *text, KContacts::Addressee *parsedAddressee)
{
    if (addressee.isEmpty())
    {
        return StorageStatus::Unsupported;
    }

    const QString serialized = VCardCodec::serialize(addressee);
    if (serialized.isEmpty())
    {
        return StorageStatus::ParseError;
    }

    const KContacts::Addressee parsed = VCardCodec::parse(serialized);
    if (!ContactValidation::isSupportedAddressee(parsed))
    {
        return StorageStatus::Unsupported;
    }

    if (text)
    {
        *text = serialized;
    }
    if (parsedAddressee)
    {
        *parsedAddressee = parsed;
    }
    return StorageStatus::Ok;
}

} // namespace

ContactRepository::ContactRepository(const Collection &collection, const VdirIoScheduler &vdirIo)
    : m_items(collection, vdirIo)
{}

Collection ContactRepository::collection() const
{
    return m_items.collection();
}

void ContactRepository::updateCollection(const Collection &collection)
{
    m_items.updateCollection(collection);
}

bool ContactRepository::isValid() const
{
    return m_items.isValid();
}

QList<ContactRepository::ObjectIndexEntry> ContactRepository::objectIndex() const
{
    QList<ObjectIndexEntry> result;
    for (const ReadResult &readResult : readObjects())
    {
        if (readResult.isOk())
        {
            result.append(ObjectIndexEntry{readResult.object.storage, readResult.object.uid});
        }
    }
    return result;
}

StorageStatus
ContactRepository::checkCurrentItem(const QString &href, const QString &expectedEtag, StorageRef *storage) const
{
    return m_items.checkCurrentItem(href, expectedEtag, storage);
}

ContactRepository::ReadResult ContactRepository::readCurrentObject(const QString &href,
                                                                           const QString &expectedEtag) const
{
    ReadResult result;
    result.object.storage = StorageRef{m_items.collection().id, href, expectedEtag};

    const VdirItemRepository::ReadItemResult current = m_items.readCurrentItem(href, expectedEtag);
    result.object.storage = current.storage;
    if (!current.isOk())
    {
        result.status = current.status;
        return result;
    }

    result.object = ContactSnapshot{result.object.storage, result.object.uid, VCardCodec::parse(current.item.content)};
    if (!ContactValidation::isSupportedAddressee(result.object.addressee()))
    {
        result.status = StorageStatus::ParseError;
        return result;
    }

    result.object.uid = ContactValidation::contactUid(result.object.addressee());
    result.object = ContactSnapshot{result.object.storage, result.object.uid, result.object.addressee()};
    result.status = StorageStatus::Ok;
    return result;
}

QList<ContactRepository::ReadResult> ContactRepository::readObjects() const
{
    QList<ReadResult> result;
    if (!isValid())
    {
        ReadResult readResult;
        readResult.status = StorageStatus::IoError;
        result.append(readResult);
        return result;
    }

    for (const VdirItemRepository::ItemState &state : m_items.itemStates())
    {
        result.append(readCurrentObject(state.href, state.etag));
    }
    return result;
}

QString ContactRepository::hrefForUid(const QString &uid) const
{
    return m_items.hrefForUid(uid);
}

StorageStatus ContactRepository::create(const QString &href, const QString &text, QString *etag) const
{
    return m_items.create(href, text, etag);
}

StorageStatus ContactRepository::replace(const QString &href,
                                             const QString &text,
                                             const QString &expectedEtag,
                                             QString *newEtag) const
{
    return m_items.replace(href, text, expectedEtag, newEtag);
}

StorageStatus ContactRepository::remove(const StorageRef &storage) const
{
    return m_items.remove(storage);
}

StorageStatus ContactRepository::createContact(const QString &href,
                                                   const KContacts::Addressee &addressee,
                                                   QString *etag,
                                                   KContacts::Addressee *parsedAddressee) const
{
    QString text;
    const StorageStatus serializeStatus = serializeContact(addressee, &text, parsedAddressee);
    if (serializeStatus != StorageStatus::Ok)
    {
        return serializeStatus;
    }
    return create(href, text, etag);
}

StorageResult<ContactSnapshot> ContactRepository::addObject(ContactSnapshot object) const
{
    StorageResult<ContactSnapshot> result;
    result.snapshot = object;

    if (!isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }
    if (object.addressee().isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const QString originalUid = object.uid.isEmpty() ? object.addressee().uid() : object.uid;
    const bool organizerAuthoredUid = originalUid.isEmpty() && object.storage.href.isEmpty();
    const int attempts = organizerAuthoredUid ? 2 : 1;

    QString href;
    QString etag;
    KContacts::Addressee parsedAddressee;
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        KContacts::Addressee addressee = object.clonedAddressee();
        const QString uid = organizerAuthoredUid ? Vdir::randomUid() : originalUid;
        if (uid.isEmpty())
        {
            result.status = StorageStatus::Unsupported;
            return result;
        }
        if (addressee.uid().isEmpty())
        {
            addressee.setUid(uid);
        }

        href = object.storage.href.isEmpty() ? hrefForUid(uid) : object.storage.href;
        const StorageStatus createStatus = createContact(href, addressee, &etag, &parsedAddressee);
        if (createStatus == StorageStatus::Ok)
        {
            break;
        }
        if (createStatus != StorageStatus::Conflict)
        {
            result.status = createStatus;
            return result;
        }
        href.clear();
        etag.clear();
    }
    if (etag.isEmpty())
    {
        result.status = StorageStatus::Conflict;
        return result;
    }

    result.status = StorageStatus::Ok;
    result.snapshot.storage = StorageRef{m_items.collection().id, href, etag};
    result.snapshot.uid = ContactValidation::contactUid(parsedAddressee);
    result.snapshot = ContactSnapshot{result.snapshot.storage, result.snapshot.uid, parsedAddressee};
    return result;
}

StorageStatus ContactRepository::replaceContact(const QString &href,
                                                    const KContacts::Addressee &addressee,
                                                    const QString &expectedEtag,
                                                    QString *newEtag,
                                                    KContacts::Addressee *parsedAddressee) const
{
    QString text;
    const StorageStatus serializeStatus = serializeContact(addressee, &text, parsedAddressee);
    if (serializeStatus != StorageStatus::Ok)
    {
        return serializeStatus;
    }
    return replace(href, text, expectedEtag, newEtag);
}

StorageResult<ContactSnapshot> ContactRepository::replaceObject(ContactSnapshot object) const
{
    StorageResult<ContactSnapshot> result;
    result.snapshot = object;

    if (!isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }
    if (object.addressee().isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    QString uid = object.uid.isEmpty() ? object.addressee().uid() : object.uid;
    if (uid.isEmpty())
    {
        uid = Vdir::randomUid();
    }
    if (object.addressee().uid().isEmpty())
    {
        KContacts::Addressee addressee = object.clonedAddressee();
        addressee.setUid(uid);
        object = ContactSnapshot{object.storage, object.uid, addressee};
    }

    KContacts::Addressee parsedAddressee;
    QString newEtag;
    const StorageStatus updateStatus =
        replaceContact(object.storage.href, object.addressee(), object.storage.etag, &newEtag, &parsedAddressee);
    if (updateStatus != StorageStatus::Ok)
    {
        result.status = updateStatus;
        return result;
    }

    result.status = StorageStatus::Ok;
    result.snapshot.storage = StorageRef{m_items.collection().id, object.storage.href, newEtag};
    result.snapshot.uid = ContactValidation::contactUid(parsedAddressee);
    result.snapshot = ContactSnapshot{result.snapshot.storage, result.snapshot.uid, parsedAddressee};
    return result;
}
