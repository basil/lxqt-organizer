#include "contacteditormapper.h"

#include "calendarutils.h"
#include "contactobjectutils.h"
#include "contactutils.h"

#include <QDomElement>

#include <KContacts/Addressee>
#include <KContacts/Address>
#include <KContacts/PhoneNumber>

namespace {

void applyContactFieldsToAddressee(KContacts::Addressee &addressee,
                                   const QString &firstName,
                                   const QString &middleNames,
                                   const QString &lastName,
                                   const QString &email,
                                   const QString &street,
                                   const QString &district,
                                   const QString &city,
                                   const QString &county,
                                   const QString &postcode,
                                   const QString &country,
                                   const QString &phoneNumber,
                                   const QDate &birthDate,
                                   int addToCalendar)
{
    ContactUtils::setNameParts(addressee, firstName, middleNames, lastName);
    ContactUtils::setPrimaryEmail(addressee, email);
    ContactUtils::setPrimaryStreet(addressee, street);
    ContactUtils::setPrimaryDistrict(addressee, district);
    ContactUtils::setPrimaryCity(addressee, city);
    ContactUtils::setPrimaryCounty(addressee, county);
    ContactUtils::setPrimaryPostcode(addressee, postcode);
    ContactUtils::setPrimaryCountry(addressee, country);
    ContactUtils::setPrimaryTelephone(addressee, phoneNumber);
    addressee.setBirthday(birthDate.isValid() ? birthDate : QDate());
    ContactUtils::setAddToCalendar(addressee, addToCalendar);
}

} // namespace

namespace ContactEditorMapper {

ContactEditorData fromAddressee(const KContacts::Addressee &addressee)
{
    ContactEditorData data;
    const KContacts::Address preferredAddress = addressee.address(KContacts::Address::Pref);
    const KContacts::PhoneNumber preferredPhone = addressee.phoneNumber(KContacts::PhoneNumber::Pref);
    data.firstName = addressee.givenName();
    data.middleNames = addressee.additionalName();
    data.lastName = addressee.familyName();
    data.email = addressee.preferredEmail();
    data.street = preferredAddress.street();
    data.district = ContactUtils::primaryDistrict(addressee);
    data.city = preferredAddress.locality();
    data.county = preferredAddress.region();
    data.postcode = preferredAddress.postalCode();
    data.country = preferredAddress.country();
    data.phoneNumber = preferredPhone.number();
    data.birthDate = addressee.birthday().date();
    data.addToCalendar = ContactUtils::addToCalendar(addressee);
    return data;
}

ContactEditorData fromContact(const ContactSnapshot &contact)
{
    return fromAddressee(contact.addressee());
}

void applyToAddressee(const ContactEditorData &data, KContacts::Addressee &addressee)
{
    applyContactFieldsToAddressee(addressee,
                                  data.firstName,
                                  data.middleNames,
                                  data.lastName,
                                  data.email,
                                  data.street,
                                  data.district,
                                  data.city,
                                  data.county,
                                  data.postcode,
                                  data.country,
                                  data.phoneNumber,
                                  data.birthDate,
                                  data.addToCalendar);
}

ContactSnapshot contactFromEditorData(const ContactEditorData &data)
{
    ContactSnapshot contact;
    return applyToContact(contact, data);
}

ContactSnapshot applyToContact(ContactSnapshot contact, const ContactEditorData &data)
{
    KContacts::Addressee addressee = contact.clonedAddressee();
    applyToAddressee(data, addressee);
    contact.setAddressee(addressee);
    return contact;
}

ContactSnapshot contactFromXmlElement(const QDomElement &element)
{
    ContactSnapshot contact;
    KContacts::Addressee addressee = contact.clonedAddressee();
    if (!ContactObjectUtils::applyVCard(element, addressee))
    {
        ContactEditorData contactData;
        contactData.firstName = element.attribute(QStringLiteral("FirstName"));
        contactData.middleNames = element.attribute(QStringLiteral("MidName"));
        contactData.lastName = element.attribute(QStringLiteral("LastName"));
        contactData.email = element.attribute(QStringLiteral("Email"));
        contactData.street = element.attribute(QStringLiteral("Street"));
        contactData.district = element.attribute(QStringLiteral("District"));
        contactData.city = element.attribute(QStringLiteral("City"));
        contactData.county = element.attribute(QStringLiteral("County"));
        contactData.postcode = element.attribute(QStringLiteral("Postcode"));
        contactData.country = element.attribute(QStringLiteral("Country"));
        contactData.phoneNumber = element.attribute(QStringLiteral("Telephone"));
        contactData.birthDate = CalendarUtils::parseDate(element.attribute(QStringLiteral("BirthDate")));
        contactData.addToCalendar = element.attribute(QStringLiteral("AddToCal")).toInt();
        applyToAddressee(contactData, addressee);
    }
    contact.setAddressee(addressee);
    return contact;
}

} // namespace ContactEditorMapper
