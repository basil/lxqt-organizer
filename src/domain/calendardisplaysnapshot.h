#ifndef CALENDARDISPLAYSNAPSHOT_H
#define CALENDARDISPLAYSNAPSHOT_H

#include "eventdatetime.h"
#include "itemidentity.h"

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUrl>

struct EventDisplaySnapshot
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
    int priority = 5;
    CalendarUtils::HighlightMode highlightMode = CalendarUtils::HighlightMode::Always;
    bool allDay = false;
    bool completed = false;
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
    CalendarUtils::HighlightMode highlightMode = CalendarUtils::HighlightMode::Always;
    bool hasDue = false;
    bool completed = false;
};

#endif // CALENDARDISPLAYSNAPSHOT_H
