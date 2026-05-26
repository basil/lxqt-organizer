#ifndef INCIDENCEFIELDS_H
#define INCIDENCEFIELDS_H

#include "highlightmode.h"

#include <QDate>
#include <QString>
#include <QUrl>

#include <KCalendarCore/Event>
#include <KCalendarCore/Incidence>
#include <KCalendarCore/Todo>

namespace CalendarUtils {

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

bool isEventCompleted(const KCalendarCore::Event::Ptr &event);
void setEventCompleted(const KCalendarCore::Event::Ptr &event, bool completed);

bool isRollForwardEnabled(const KCalendarCore::Todo::Ptr &todo);
void setRollForwardEnabled(const KCalendarCore::Todo::Ptr &todo, bool enabled);
QDate originalDueDate(const KCalendarCore::Todo::Ptr &todo);
void setOriginalDueDate(const KCalendarCore::Todo::Ptr &todo, const QDate &date);

} // namespace CalendarUtils

#endif // INCIDENCEFIELDS_H
