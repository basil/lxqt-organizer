#include "contactvalidation.h"

namespace ContactValidation {

bool isSupportedAddressee(const KContacts::Addressee &addressee)
{
    return !addressee.isEmpty();
}

QString contactUid(const KContacts::Addressee &addressee)
{
    return addressee.uid();
}

} // namespace ContactValidation
