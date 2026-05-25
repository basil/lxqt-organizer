#include "organizerimportexport.h"

#include "appointmentxml.h"
#include "contacteditormapper.h"
#include "contactobjectutils.h"
#include "contactutils.h"

#include <QFile>
#include <QTextStream>

namespace OrganizerImportExport {

QDomDocument contactsDocument(const QList<ContactSnapshot> &contacts)
{
    QDomDocument document;
    QDomElement root = document.createElement(QStringLiteral("Contacts"));
    document.appendChild(root);
    for (const ContactSnapshot &contactSnapshot : contacts)
    {
        const ContactDisplaySnapshot display = CalendarSnapshot::contactDisplaySnapshot(contactSnapshot);
        QDomElement contact = document.createElement(QStringLiteral("Contact"));
        contact.setAttribute(QStringLiteral("FirstName"), display.givenName);
        contact.setAttribute(QStringLiteral("MidName"), display.additionalName);
        contact.setAttribute(QStringLiteral("LastName"), display.familyName);
        contact.setAttribute(QStringLiteral("Email"), display.preferredEmail);
        contact.setAttribute(QStringLiteral("Street"), display.street);
        contact.setAttribute(QStringLiteral("District"), display.district);
        contact.setAttribute(QStringLiteral("City"), display.city);
        contact.setAttribute(QStringLiteral("County"), display.county);
        contact.setAttribute(QStringLiteral("Postcode"), display.postcode);
        contact.setAttribute(QStringLiteral("Country"), display.country);
        contact.setAttribute(QStringLiteral("Telephone"), display.phoneNumber);
        contact.setAttribute(QStringLiteral("BirthDate"),
                             display.birthday.isValid() ? display.birthday.toString() : QString());
        contact.setAttribute(QStringLiteral("AddToCal"),
                             QString::number(ContactUtils::addToCalendar(contactSnapshot.addressee())));
        ContactObjectUtils::appendVCard(document, contact, contactSnapshot.addressee());
        root.appendChild(contact);
    }
    return document;
}

QList<ContactSnapshot> contactsFromDocument(const QDomDocument &document)
{
    QList<ContactSnapshot> contacts;
    const QDomNodeList nodes = document.firstChildElement().elementsByTagName(QStringLiteral("Contact"));
    for (int i = 0; i < nodes.count(); ++i)
    {
        const QDomNode node = nodes.at(i);
        if (node.isElement())
        {
            contacts.append(ContactEditorMapper::contactFromXmlElement(node.toElement()));
        }
    }
    return contacts;
}

QDomDocument appointmentsDocument(const QList<CalendarObject> &objects, int weekStart)
{
    return AppointmentXml::exportDocument(objects, weekStart);
}

QList<AppointmentImportData> appointmentsFromDocument(const QDomDocument &document, int weekStart)
{
    return AppointmentXml::importData(document, weekStart);
}

bool saveXmlDocument(const QString &fileName, const QDomDocument &document)
{
    if (fileName.isEmpty())
    {
        return false;
    }
    QFile file(fileName);
    if (!file.open(QFile::WriteOnly | QFile::Text))
    {
        return false;
    }
    QTextStream stream(&file);
    stream << document.toString();
    return stream.status() == QTextStream::Ok;
}

bool loadXmlDocument(const QString &fileName, QDomDocument *document)
{
    if (fileName.isEmpty() || !document)
    {
        return false;
    }
    QFile file(fileName);
    if (!file.open(QFile::ReadOnly | QFile::Text))
    {
        return false;
    }
    return static_cast<bool>(document->setContent(&file));
}

} // namespace OrganizerImportExport
