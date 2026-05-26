#ifndef CONTACTSNAPSHOT_H
#define CONTACTSNAPSHOT_H

#include "itemidentity.h"

#include <QString>

#include <memory>

namespace KContacts {
class Addressee;
}

struct ContactSnapshot
{
    ContactSnapshot();
    ContactSnapshot(const StorageRef &storageRef,
                    const QString &contactUid,
                    const KContacts::Addressee &contactAddressee);

    StorageRef storage;
    QString uid;

    const KContacts::Addressee &addressee() const;
    KContacts::Addressee clonedAddressee() const;

private:
    std::shared_ptr<const KContacts::Addressee> m_addressee;
};

struct ContactDisplaySnapshot
{
    CollectionSummary collection;
    QString givenName;
    QString additionalName;
    QString familyName;
    QString preferredEmail;
    QString street;
    QString district;
    QString city;
    QString county;
    QString postcode;
    QString country;
    QString phoneNumber;
    bool isEmpty = true;
};

namespace CalendarSnapshot {

ContactDisplaySnapshot contactDisplaySnapshot(const ContactSnapshot &contact);
ContactDisplaySnapshot contactDisplaySnapshot(const ContactSnapshot &contact, const CollectionSummary &collection);

} // namespace CalendarSnapshot

#endif // CONTACTSNAPSHOT_H
