#include "calendarutils.h"

#include <KCalendarCore/Attachment>

namespace {

constexpr auto CustomPropertyApp = "LXQT-ORGANIZER";
constexpr auto HighlightPropertyKey = "HILITE";
constexpr auto EarlyWarningPropertyKey = "EARLY-WARNING-DAYS";
constexpr auto EventCompletedPropertyKey = "COMPLETED";
constexpr auto RollForwardPropertyKey = "ROLLFORWARD";
constexpr auto OriginalDuePropertyKey = "ORIGINAL-DUE";
constexpr int DefaultEarlyWarningDays = 1;
constexpr int MaxEarlyWarningDays = 15;

} // namespace

namespace CalendarUtils {

QString summary(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? QString() : event->summary();
}

QString location(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? QString() : event->location();
}

QString description(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? QString() : event->description();
}

QUrl url(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? QUrl() : event->url();
}

void setUrl(const KCalendarCore::Event::Ptr &event, const QUrl &url)
{
    if (!event.isNull())
    {
        event->setUrl(url);
    }
}

QString attachmentUri(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull())
    {
        return {};
    }
    const KCalendarCore::Attachment::List attachments = event->attachments();
    for (const KCalendarCore::Attachment &attachment : attachments)
    {
        if (attachment.isUri())
        {
            return attachment.uri();
        }
    }
    return {};
}

void setAttachmentUri(const KCalendarCore::Event::Ptr &event, const QString &uri)
{
    if (event.isNull())
    {
        return;
    }
    event->clearAttachments();
    const QString trimmed = uri.trimmed();
    if (!trimmed.isEmpty())
    {
        event->addAttachment(KCalendarCore::Attachment(trimmed));
    }
}

HighlightMode highlightMode(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (incidence.isNull())
    {
        return HighlightMode::Always;
    }

    const QString value = incidence->customProperty(CustomPropertyApp, HighlightPropertyKey).toLower();
    if (value == QLatin1String("never"))
    {
        return HighlightMode::Never;
    }
    if (value == QLatin1String("future") || value == QLatin1String("expire"))
    {
        return HighlightMode::Future;
    }
    if (value == QLatin1String("holiday"))
    {
        return HighlightMode::Holiday;
    }
    return HighlightMode::Always;
}

QString highlightModeString(HighlightMode mode)
{
    switch (mode)
    {
    case HighlightMode::Never:
        return QStringLiteral("never");
    case HighlightMode::Future:
        return QStringLiteral("future");
    case HighlightMode::Holiday:
        return QStringLiteral("holiday");
    case HighlightMode::Always:
    default:
        return QStringLiteral("always");
    }
}

void setHighlightMode(const KCalendarCore::Incidence::Ptr &incidence, HighlightMode mode)
{
    if (incidence.isNull())
    {
        return;
    }

    incidence->setCustomProperty(CustomPropertyApp, HighlightPropertyKey, highlightModeString(mode));
}

int earlyWarningDays(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (incidence.isNull())
    {
        return DefaultEarlyWarningDays;
    }

    bool ok = false;
    const int days = incidence->customProperty(CustomPropertyApp, EarlyWarningPropertyKey).toInt(&ok);
    return ok ? qBound(0, days, MaxEarlyWarningDays) : DefaultEarlyWarningDays;
}

void setEarlyWarningDays(const KCalendarCore::Incidence::Ptr &incidence, int days)
{
    if (incidence.isNull())
    {
        return;
    }

    incidence->setCustomProperty(
        CustomPropertyApp, EarlyWarningPropertyKey, QString::number(qBound(0, days, MaxEarlyWarningDays)));
}

bool isEventCompleted(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull())
    {
        return false;
    }

    const QString value = event->customProperty(CustomPropertyApp, EventCompletedPropertyKey).trimmed().toLower();
    return value == QLatin1String("true") || value == QLatin1String("yes") || value == QLatin1String("1");
}

void setEventCompleted(const KCalendarCore::Event::Ptr &event, bool completed)
{
    if (event.isNull())
    {
        return;
    }

    event->setCustomProperty(
        CustomPropertyApp, EventCompletedPropertyKey, completed ? QStringLiteral("true") : QStringLiteral("false"));
}

bool isRollForwardEnabled(const KCalendarCore::Todo::Ptr &todo)
{
    if (todo.isNull())
    {
        return false;
    }

    const QString value = todo->customProperty(CustomPropertyApp, RollForwardPropertyKey).trimmed().toLower();
    return value == QLatin1String("true") || value == QLatin1String("yes") || value == QLatin1String("1");
}

void setRollForwardEnabled(const KCalendarCore::Todo::Ptr &todo, bool enabled)
{
    if (todo.isNull())
    {
        return;
    }

    if (enabled)
    {
        todo->setCustomProperty(CustomPropertyApp, RollForwardPropertyKey, QStringLiteral("TRUE"));
    }
    else
    {
        todo->removeCustomProperty(CustomPropertyApp, RollForwardPropertyKey);
        todo->removeCustomProperty(CustomPropertyApp, OriginalDuePropertyKey);
    }
}

QDate originalDueDate(const KCalendarCore::Todo::Ptr &todo)
{
    if (todo.isNull())
    {
        return {};
    }

    return QDate::fromString(todo->customProperty(CustomPropertyApp, OriginalDuePropertyKey), Qt::ISODate);
}

void setOriginalDueDate(const KCalendarCore::Todo::Ptr &todo, const QDate &date)
{
    if (todo.isNull())
    {
        return;
    }

    if (date.isValid())
    {
        todo->setCustomProperty(CustomPropertyApp, OriginalDuePropertyKey, date.toString(Qt::ISODate));
    }
    else
    {
        todo->removeCustomProperty(CustomPropertyApp, OriginalDuePropertyKey);
    }
}

} // namespace CalendarUtils
