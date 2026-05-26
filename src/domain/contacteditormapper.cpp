#include "contacteditormapper.h"

#include "contactutils.h"

#include <KContacts/Addressee>
#include <KContacts/Address>
#include <KContacts/PhoneNumber>

namespace {

void applyContactFieldsToAddressee(KContacts::Addressee &addressee, const ContactEditorData &data)
{
    const KContacts::Address preferredAddress = addressee.address(KContacts::Address::Pref);
    const KContacts::PhoneNumber preferredPhone = addressee.phoneNumber(KContacts::PhoneNumber::Pref);

    if (data.firstName != addressee.givenName().trimmed() || data.middleNames != addressee.additionalName().trimmed() ||
        data.lastName != addressee.familyName().trimmed())
    {
        ContactUtils::setNameParts(addressee, data.firstName, data.middleNames, data.lastName);
    }
    if (data.email != addressee.preferredEmail().trimmed())
    {
        ContactUtils::setPrimaryEmail(addressee, data.email);
    }
    if (data.street != preferredAddress.street().trimmed())
    {
        ContactUtils::setPrimaryStreet(addressee, data.street);
    }
    if (data.district != ContactUtils::primaryDistrict(addressee).trimmed())
    {
        ContactUtils::setPrimaryDistrict(addressee, data.district);
    }
    if (data.city != preferredAddress.locality().trimmed())
    {
        ContactUtils::setPrimaryCity(addressee, data.city);
    }
    if (data.county != preferredAddress.region().trimmed())
    {
        ContactUtils::setPrimaryCounty(addressee, data.county);
    }
    if (data.postcode != preferredAddress.postalCode().trimmed())
    {
        ContactUtils::setPrimaryPostcode(addressee, data.postcode);
    }
    if (data.country != preferredAddress.country().trimmed())
    {
        ContactUtils::setPrimaryCountry(addressee, data.country);
    }
    if (data.phoneNumber != preferredPhone.number().trimmed())
    {
        ContactUtils::setPrimaryTelephone(addressee, data.phoneNumber);
    }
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
    return data;
}

ContactEditorData fromContact(const ContactSnapshot &contact)
{
    return fromAddressee(contact.addressee());
}

void applyToAddressee(const ContactEditorData &data, KContacts::Addressee &addressee)
{
    applyContactFieldsToAddressee(addressee, data);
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
    return ContactSnapshot{contact.storage, contact.uid, addressee};
}

} // namespace ContactEditorMapper
