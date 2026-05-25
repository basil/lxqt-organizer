#ifndef CONTACTOBJECTUTILS_H
#define CONTACTOBJECTUTILS_H

#include <QString>

#include <QDomDocument>
#include <QDomElement>

#include <KContacts/Addressee>

namespace ContactObjectUtils {

bool isSupportedAddressee(const KContacts::Addressee &addressee);
QString contactUid(const KContacts::Addressee &addressee);
void appendVCard(QDomDocument &document, QDomElement &contact, const KContacts::Addressee &addressee);
bool applyVCard(const QDomElement &contact, KContacts::Addressee &addressee);

} // namespace ContactObjectUtils

#endif // CONTACTOBJECTUTILS_H
