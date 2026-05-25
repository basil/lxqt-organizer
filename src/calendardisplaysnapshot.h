#ifndef CALENDARDISPLAYSNAPSHOT_H
#define CALENDARDISPLAYSNAPSHOT_H

#include "calendarutils.h"
#include "itemidentity.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

struct AppointmentDisplaySnapshot
{
    CollectionSummary collection;
    QString summary;
    QString location;
    QString description;
    QString timeZoneId;
    QUrl url;
    QString attachmentUri;
    QDateTime start;
    QDateTime end;
    QDateTime eventRecurrenceId;
    QList<int> alarmMinutes;
    int reminderMinutes = 0;
    int earlyWarningDays = 1;
    int priority = 5;
    CalendarUtils::HighlightMode highlightMode = CalendarUtils::HighlightMode::Always;
    CalendarUtils::RecurrenceRule recurrenceRule;
    bool allDay = false;
    bool completed = false;
    bool recurs = false;
    bool hasRecurrenceId = false;
    bool thisAndFuture = false;
};

struct CalendarObjectDisplaySummary
{
    QStringList searchableText;
};

struct TaskDisplaySnapshot
{
    CollectionSummary collection;
    QString summary;
    QString description;
    QDateTime due;
    int priority = 5;
    int earlyWarningDays = 1;
    CalendarUtils::HighlightMode highlightMode = CalendarUtils::HighlightMode::Always;
    bool hasDue = false;
    bool recurs = false;
    bool completed = false;
};

#endif // CALENDARDISPLAYSNAPSHOT_H
