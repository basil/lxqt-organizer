#include "vcardcodec.h"

#include <QByteArray>

#include <KContacts/VCardConverter>

namespace VCardCodec {

KContacts::Addressee parse(const QString &text)
{
    if (text.trimmed().isEmpty())
    {
        return {};
    }

    KContacts::VCardConverter converter;
    const KContacts::Addressee::List addressees = converter.parseVCards(text.toUtf8());
    return addressees.size() == 1 ? addressees.constFirst() : KContacts::Addressee();
}

QString serialize(const KContacts::Addressee &addressee)
{
    KContacts::VCardConverter converter;
    const QByteArray data = converter.createVCard(addressee, KContacts::VCardConverter::v4_0);
    return QString::fromUtf8(data);
}

} // namespace VCardCodec
