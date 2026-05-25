#ifndef CALENDARUTILS_H
#define CALENDARUTILS_H

#include "calendarrecurrence.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QTime>
#include <QUrl>

#include <KCalendarCore/Event>
#include <KCalendarCore/Incidence>
#include <KCalendarCore/Todo>

namespace CalendarUtils {

KCalendarCore::Event::Ptr createEvent();

QDate parseDate(const QString &value);
QTime parseTime(const QString &value);
int normalizedPriority(int priority);

QString summary(const KCalendarCore::Event::Ptr &event);

QString location(const KCalendarCore::Event::Ptr &event);

QString description(const KCalendarCore::Event::Ptr &event);

QUrl url(const KCalendarCore::Event::Ptr &event);
void setUrl(const KCalendarCore::Event::Ptr &event, const QUrl &url);

QString attachmentUri(const KCalendarCore::Event::Ptr &event);
void setAttachmentUri(const KCalendarCore::Event::Ptr &event, const QString &uri);

HighlightMode highlightMode(const KCalendarCore::Incidence::Ptr &incidence);
QString highlightModeString(HighlightMode mode);
void setHighlightMode(const KCalendarCore::Incidence::Ptr &incidence, HighlightMode mode);

int earlyWarningDays(const KCalendarCore::Incidence::Ptr &incidence);
void setEarlyWarningDays(const KCalendarCore::Incidence::Ptr &incidence, int days);

bool isEventCompleted(const KCalendarCore::Event::Ptr &event);
void setEventCompleted(const KCalendarCore::Event::Ptr &event, bool completed);

bool isRollForwardEnabled(const KCalendarCore::Todo::Ptr &todo);
void setRollForwardEnabled(const KCalendarCore::Todo::Ptr &todo, bool enabled);
QDate originalDueDate(const KCalendarCore::Todo::Ptr &todo);
void setOriginalDueDate(const KCalendarCore::Todo::Ptr &todo, const QDate &date);

RecurrenceRule recurrenceRule(const KCalendarCore::Incidence::Ptr &incidence,
                              const QDate &defaultEndDate = QDate(),
                              int defaultWeekStart = 1);
void setEventRecurrenceRule(const KCalendarCore::Event::Ptr &event, const RecurrenceRule &rule);
void setTodoRecurrenceRule(const KCalendarCore::Todo::Ptr &todo, const RecurrenceRule &rule);

QString timeZoneId(const KCalendarCore::Event::Ptr &event);
void setTimeZoneId(const KCalendarCore::Event::Ptr &event, const QString &timeZoneId);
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

int hasReminder(const KCalendarCore::Event::Ptr &event);
int reminderMinutes(const KCalendarCore::Event::Ptr &event);
void setReminderMinutes(const KCalendarCore::Event::Ptr &event, int reminderMinutes);
QList<int> alarmMinutes(const KCalendarCore::Event::Ptr &event);
void setAlarmMinutes(const KCalendarCore::Event::Ptr &event, const QList<int> &alarmMinutes);

} // namespace CalendarUtils

#endif // CALENDARUTILS_H
