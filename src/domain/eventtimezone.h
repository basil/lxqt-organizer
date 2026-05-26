#ifndef EVENTTIMEZONE_H
#define EVENTTIMEZONE_H

#include <QString>

#include <KCalendarCore/Event>

namespace EventTimeZone {

QString timeZoneId(const KCalendarCore::Event::Ptr &event);
void setTimeZoneId(const KCalendarCore::Event::Ptr &event, const QString &timeZoneId);

} // namespace EventTimeZone

#endif // EVENTTIMEZONE_H
