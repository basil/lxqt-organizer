#ifndef VCARD_H
#define VCARD_H

#include <QString>

#include <KContacts/Addressee>

namespace VCard {

struct Codec
{};

KContacts::Addressee parse(const QString &text);
QString serialize(const KContacts::Addressee &addressee);

} // namespace VCard

#endif // VCARD_H
