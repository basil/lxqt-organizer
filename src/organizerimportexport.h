#ifndef ORGANIZERIMPORTEXPORT_H
#define ORGANIZERIMPORTEXPORT_H

#include "appointmentcommands.h"
#include "calendarsnapshot.h"
#include "contactsnapshot.h"

#include <QDomDocument>
#include <QList>
#include <QString>

namespace OrganizerImportExport {

QDomDocument contactsDocument(const QList<ContactSnapshot> &contacts);
QList<ContactSnapshot> contactsFromDocument(const QDomDocument &document);
QDomDocument appointmentsDocument(const QList<CalendarObject> &objects, int weekStart);
QList<AppointmentImportData> appointmentsFromDocument(const QDomDocument &document, int weekStart);
bool saveXmlDocument(const QString &fileName, const QDomDocument &document);
bool loadXmlDocument(const QString &fileName, QDomDocument *document);

} // namespace OrganizerImportExport

#endif // ORGANIZERIMPORTEXPORT_H
