#include "contactsnapshot.h"

#include <KContacts/Addressee>

ContactSnapshot::ContactSnapshot()
    : m_addressee(std::make_shared<KContacts::Addressee>())
{}

ContactSnapshot::ContactSnapshot(const StorageRef &storageRef,
                                 const QString &contactUid,
                                 const KContacts::Addressee &contactAddressee)
    : storage(storageRef)
    , uid(contactUid)
    , m_addressee(std::make_shared<KContacts::Addressee>(contactAddressee))
{}

const KContacts::Addressee &ContactSnapshot::addressee() const
{
    return *m_addressee;
}

KContacts::Addressee ContactSnapshot::clonedAddressee() const
{
    return *m_addressee;
}

void ContactSnapshot::setAddressee(const KContacts::Addressee &addressee)
{
    *m_addressee = addressee;
}
