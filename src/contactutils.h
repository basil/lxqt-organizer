#ifndef CONTACTUTILS_H
#define CONTACTUTILS_H

#include <QString>

#include <KContacts/Addressee>

namespace ContactUtils {

void setNameParts(KContacts::Addressee &addressee,
                  const QString &firstName,
                  const QString &middleNames,
                  const QString &lastName);

void setPrimaryEmail(KContacts::Addressee &addressee, const QString &email);
void setPrimaryTelephone(KContacts::Addressee &addressee, const QString &telephone);
void setPrimaryStreet(KContacts::Addressee &addressee, const QString &street);
QString primaryDistrict(const KContacts::Addressee &addressee);
void setPrimaryDistrict(KContacts::Addressee &addressee, const QString &district);
void setPrimaryCity(KContacts::Addressee &addressee, const QString &city);
void setPrimaryCounty(KContacts::Addressee &addressee, const QString &county);
void setPrimaryPostcode(KContacts::Addressee &addressee, const QString &postcode);
void setPrimaryCountry(KContacts::Addressee &addressee, const QString &country);
int addToCalendar(const KContacts::Addressee &addressee);
void setAddToCalendar(KContacts::Addressee &addressee, int addToCalendar);

} // namespace ContactUtils

#endif // CONTACTUTILS_H
