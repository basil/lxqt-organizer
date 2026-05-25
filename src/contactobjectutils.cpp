#include "contactobjectutils.h"

#include "vcard.h"

namespace ContactObjectUtils {

bool isSupportedAddressee(const KContacts::Addressee &addressee)
{
    return !addressee.isEmpty();
}

QString contactUid(const KContacts::Addressee &addressee)
{
    return addressee.uid();
}

void appendVCard(QDomDocument &document, QDomElement &contact, const KContacts::Addressee &addressee)
{
    const QString serialized = VCard::serialize(addressee);
    if (serialized.isEmpty())
    {
        return;
    }

    QDomElement vcard = document.createElement(QStringLiteral("VCard"));
    vcard.setAttribute(QStringLiteral("Encoding"), QStringLiteral("base64"));
    vcard.appendChild(document.createTextNode(QString::fromLatin1(serialized.toUtf8().toBase64())));
    contact.appendChild(vcard);
}

bool applyVCard(const QDomElement &contact, KContacts::Addressee &addressee)
{
    const QDomElement vcard = contact.firstChildElement(QStringLiteral("VCard"));
    if (vcard.isNull())
    {
        return false;
    }

    QString serialized;
    if (vcard.attribute(QStringLiteral("Encoding")).compare(QStringLiteral("base64"), Qt::CaseInsensitive) == 0)
    {
        serialized = QString::fromUtf8(QByteArray::fromBase64(vcard.text().trimmed().toLatin1()));
    }
    else
    {
        serialized = vcard.text();
    }

    const KContacts::Addressee parsed = VCard::parse(serialized);
    if (!isSupportedAddressee(parsed))
    {
        return false;
    }

    addressee = parsed;
    return true;
}

} // namespace ContactObjectUtils
