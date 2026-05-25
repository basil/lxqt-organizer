#ifndef CALENDAREDITORDATA_H
#define CALENDAREDITORDATA_H

#include "calendarrecurrence.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QTime>

struct EventFields
{
    QString title;
    QString location;
    QString description;
    QString url;
    QString attachmentUri;
    QString timeZoneId;
    QString collectionId;
    QDate date;
    QTime startTime;
    QTime endTime;
    bool allDay = false;
    QList<int> alarmMinutes;
    int reminderMinutes = 0;
    int earlyWarningDays = 1;
    int priority = 5;
    bool completed = false;
    CalendarUtils::HighlightMode highlightMode = CalendarUtils::HighlightMode::Always;
    CalendarUtils::RecurrenceRule recurrenceRule;

    QString validationError() const;
    bool operator==(const EventFields &) const = default;
};

struct TaskFields
{
    QString title;
    QString description;
    QString collectionId;
    bool hasDue = false;
    QDateTime due;
    int priority = 5;
    bool completed = false;
    bool rollForward = false;
    int earlyWarningDays = 1;
    CalendarUtils::HighlightMode highlightMode = CalendarUtils::HighlightMode::Always;
    CalendarUtils::RecurrenceRule recurrenceRule;

    QString validationError() const;
    bool operator==(const TaskFields &) const = default;
};

#endif // CALENDAREDITORDATA_H
