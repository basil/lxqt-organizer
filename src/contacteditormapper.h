#ifndef CONTACTEDITORMAPPER_H
#define CONTACTEDITORMAPPER_H

#include "contacteditordata.h"
#include "contactsnapshot.h"

namespace KContacts {
class Addressee;
}
class QDomElement;

namespace ContactEditorMapper {

ContactEditorData fromAddressee(const KContacts::Addressee &addressee);
ContactEditorData fromContact(const ContactSnapshot &contact);
void applyToAddressee(const ContactEditorData &data, KContacts::Addressee &addressee);
ContactSnapshot contactFromEditorData(const ContactEditorData &data);
ContactSnapshot applyToContact(ContactSnapshot contact, const ContactEditorData &data);
ContactSnapshot contactFromXmlElement(const QDomElement &element);

} // namespace ContactEditorMapper

#endif // CONTACTEDITORMAPPER_H
