#ifndef CONTACTVALIDATION_H
#define CONTACTVALIDATION_H

#include <QString>

#include <KContacts/Addressee>

namespace ContactValidation {

bool isSupportedAddressee(const KContacts::Addressee &addressee);
QString contactUid(const KContacts::Addressee &addressee);

} // namespace ContactValidation

#endif // CONTACTVALIDATION_H
