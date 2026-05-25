#include "calendarutils.h"

#include <KCalendarCore/Alarm>
#include <KCalendarCore/Duration>

#include <algorithm>
#include <limits>

namespace {

constexpr int MaxAlarmMinutes = std::numeric_limits<int>::max() / 60;

KCalendarCore::Alarm::Ptr firstStartAlarm(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull())
    {
        return {};
    }
    for (const KCalendarCore::Alarm::Ptr &alarm : event->alarms())
    {
        if (!alarm.isNull() && alarm->hasStartOffset())
        {
            return alarm;
        }
    }
    return {};
}

QList<int> normalizedAlarmMinutes(const QList<int> &alarmMinutes)
{
    QList<int> normalized;
    for (int minutes : alarmMinutes)
    {
        minutes = qBound(0, minutes, MaxAlarmMinutes);
        if (!normalized.contains(minutes))
        {
            normalized.append(minutes);
        }
    }
    std::sort(normalized.begin(), normalized.end());
    return normalized;
}

void applyAlarms(KCalendarCore::Event *event, const QString &summary, const QList<int> &alarmMinutes)
{
    if (!event)
    {
        return;
    }

    event->clearAlarms();
    for (int minutes : normalizedAlarmMinutes(alarmMinutes))
    {
        KCalendarCore::Alarm::Ptr alarm = event->newAlarm();
        alarm->setDisplayAlarm(summary);
        alarm->setStartOffset(KCalendarCore::Duration(-(minutes * 60)));
        alarm->setEnabled(true);
    }
}

void applyAlarm(KCalendarCore::Event *event, const QString &summary, int reminderMinutes)
{
    applyAlarms(event, summary, reminderMinutes > 0 ? QList<int>({reminderMinutes}) : QList<int>());
}

} // namespace

namespace CalendarUtils {

int hasReminder(const KCalendarCore::Event::Ptr &event)
{
    return firstStartAlarm(event).isNull() ? 0 : 1;
}

int reminderMinutes(const KCalendarCore::Event::Ptr &event)
{
    const KCalendarCore::Alarm::Ptr alarm = firstStartAlarm(event);
    if (alarm.isNull() || alarm->startOffset().asSeconds() >= 0)
    {
        return 0;
    }
    return (-alarm->startOffset().asSeconds()) / 60;
}

void setReminderMinutes(const KCalendarCore::Event::Ptr &event, int reminderMinutes)
{
    if (!event.isNull())
    {
        applyAlarm(event.data(), event->summary(), reminderMinutes);
    }
}

QList<int> alarmMinutes(const KCalendarCore::Event::Ptr &event)
{
    QList<int> minutes;
    if (event.isNull())
    {
        return minutes;
    }

    for (const KCalendarCore::Alarm::Ptr &alarm : event->alarms())
    {
        if (alarm.isNull() || !alarm->hasStartOffset())
        {
            continue;
        }
        const int seconds = alarm->startOffset().asSeconds();
        if (seconds <= 0)
        {
            minutes.append((-seconds) / 60);
        }
    }
    return normalizedAlarmMinutes(minutes);
}

void setAlarmMinutes(const KCalendarCore::Event::Ptr &event, const QList<int> &alarmMinutes)
{
    if (!event.isNull())
    {
        applyAlarms(event.data(), event->summary(), alarmMinutes);
    }
}

} // namespace CalendarUtils
