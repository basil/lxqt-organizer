#include "remindercontroller.h"

#include "reminderwindow.h"

#include <algorithm>

ReminderController::ReminderController(const AppointmentReader &reader)
    : m_reader(reader)
{}

const AppointmentReader &ReminderController::reader() const
{
    return m_reader;
}

QDateTime ReminderController::suppressedUntil(const QString &itemKey) const
{
    return m_suppressedReminderUntil.value(itemKey);
}

void ReminderController::suppressFor(const QString &itemKey, const QDateTime &until)
{
    m_suppressedReminderUntil.insert(itemKey, until);
}

QDateTime ReminderController::firedUntil(const QString &itemKey, int alarmMinutes) const
{
    return m_firedReminderUntil.value(itemKey).value(alarmMinutes);
}

void ReminderController::markFiredUntil(const QString &itemKey, int alarmMinutes, const QDateTime &until)
{
    m_firedReminderUntil[itemKey].insert(alarmMinutes, until);
}

QList<QPointer<ReminderWindow>> ReminderController::activeWindows(const QString &itemKey) const
{
    return m_activeReminderWindows.value(itemKey);
}

QList<QString> ReminderController::activeWindowKeys() const
{
    return m_activeReminderWindows.keys();
}

void ReminderController::addActiveWindow(const QString &itemKey, ReminderWindow *window)
{
    m_activeReminderWindows[itemKey].append(QPointer<ReminderWindow>(window));
}

void ReminderController::removeActiveWindow(const QString &itemKey, ReminderWindow *window)
{
    auto it = m_activeReminderWindows.find(itemKey);
    if (it == m_activeReminderWindows.end())
    {
        return;
    }
    auto &windows = it.value();
    windows.erase(std::remove_if(windows.begin(),
                                 windows.end(),
                                 [window](const QPointer<ReminderWindow> &entry) {
                                     return entry.isNull() || entry.data() == window;
                                 }),
                  windows.end());
    if (windows.isEmpty())
    {
        m_activeReminderWindows.erase(it);
    }
}

void ReminderController::pruneState(const QSet<QString> &currentItemKeys, const QDateTime &now)
{
    for (auto it = m_suppressedReminderUntil.begin(); it != m_suppressedReminderUntil.end();)
    {
        if (it.value() <= now)
        {
            it = m_suppressedReminderUntil.erase(it);
        }
        else
        {
            ++it;
        }
    }

    for (auto it = m_activeReminderWindows.begin(); it != m_activeReminderWindows.end();)
    {
        auto &windows = it.value();
        windows.erase(std::remove_if(windows.begin(),
                                     windows.end(),
                                     [](const QPointer<ReminderWindow> &window) { return window.isNull(); }),
                      windows.end());
        if (windows.isEmpty() || !currentItemKeys.contains(it.key()))
        {
            it = m_activeReminderWindows.erase(it);
        }
        else
        {
            ++it;
        }
    }

    for (auto it = m_firedReminderUntil.begin(); it != m_firedReminderUntil.end();)
    {
        if (!currentItemKeys.contains(it.key()))
        {
            it = m_firedReminderUntil.erase(it);
            continue;
        }
        auto &alarmExpirations = it.value();
        for (auto alarmIt = alarmExpirations.begin(); alarmIt != alarmExpirations.end();)
        {
            if (alarmIt.value() <= now)
            {
                alarmIt = alarmExpirations.erase(alarmIt);
            }
            else
            {
                ++alarmIt;
            }
        }
        if (alarmExpirations.isEmpty())
        {
            it = m_firedReminderUntil.erase(it);
        }
        else
        {
            ++it;
        }
    }
}
