#ifndef APPOINTMENTXML_H
#define APPOINTMENTXML_H

#include "appointmentcommands.h"
#include "calendarsnapshot.h"

#include <QDomDocument>
#include <QList>

namespace AppointmentXml {

QDomDocument exportDocument(const QList<CalendarObject> &calendarItems, int weekStart);
QList<AppointmentImportData> importData(const QDomDocument &document, int weekStart);

} // namespace AppointmentXml

#endif // APPOINTMENTXML_H
