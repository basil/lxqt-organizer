#ifndef EVENTDATETIME_H
#define EVENTDATETIME_H

#include "highlightmode.h"

#include <QDate>
#include <QDateTime>
#include <QTime>

#include <KCalendarCore/Event>
#include <KCalendarCore/Incidence>
#include <KCalendarCore/Todo>

namespace EventDateTime {

KCalendarCore::Event::Ptr createEvent();

QDate parseDate(const QString &value);
QTime parseTime(const QString &value);
int normalizedPriority(int priority);

QDateTime displayDateTime(const QDateTime &dateTime);

QDate date(const KCalendarCore::Event::Ptr &event);
QString dateString(const KCalendarCore::Event::Ptr &event);
void setDate(const KCalendarCore::Event::Ptr &event, const QDate &date);

QTime startTime(const KCalendarCore::Event::Ptr &event);
QString startTimeString(const KCalendarCore::Event::Ptr &event);
void setStartTime(const KCalendarCore::Event::Ptr &event, const QTime &startTime);

QTime endTime(const KCalendarCore::Event::Ptr &event);
QString endTimeString(const KCalendarCore::Event::Ptr &event);
void setEndTime(const KCalendarCore::Event::Ptr &event, const QTime &endTime);

int isFullDay(const KCalendarCore::Event::Ptr &event);
void setFullDay(const KCalendarCore::Event::Ptr &event, int isFullDay);

} // namespace EventDateTime

#endif // EVENTDATETIME_H
