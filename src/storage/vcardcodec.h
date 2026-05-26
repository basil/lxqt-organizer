#ifndef VCARDCODEC_H
#define VCARDCODEC_H

#include <QString>

#include <KContacts/Addressee>

namespace VCardCodec {

struct Codec
{};

KContacts::Addressee parse(const QString &text);
QString serialize(const KContacts::Addressee &addressee);

} // namespace VCardCodec

#endif // VCARDCODEC_H
