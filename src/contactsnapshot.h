#ifndef CONTACTSNAPSHOT_H
#define CONTACTSNAPSHOT_H

#include "itemidentity.h"

#include <QDate>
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
    void setAddressee(const KContacts::Addressee &addressee);

private:
    std::shared_ptr<KContacts::Addressee> m_addressee;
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
    QDate birthday;
};

namespace CalendarSnapshot {

ContactDisplaySnapshot contactDisplaySnapshot(const ContactSnapshot &contact);
ContactDisplaySnapshot contactDisplaySnapshot(const ContactSnapshot &contact, const CollectionSummary &collection);

} // namespace CalendarSnapshot

#endif // CONTACTSNAPSHOT_H
