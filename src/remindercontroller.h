#ifndef REMINDERCONTROLLER_H
#define REMINDERCONTROLLER_H

#include "appointmentreader.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QString>

class ReminderWindow;

class ReminderController
{
public:
    explicit ReminderController(const AppointmentReader &reader);

    const AppointmentReader &reader() const;
    QDateTime suppressedUntil(const QString &itemKey) const;
    void suppressFor(const QString &itemKey, const QDateTime &until);
    QDateTime firedUntil(const QString &itemKey, int alarmMinutes) const;
    void markFiredUntil(const QString &itemKey, int alarmMinutes, const QDateTime &until);
    QList<QPointer<ReminderWindow>> activeWindows(const QString &itemKey) const;
    QList<QString> activeWindowKeys() const;
    void addActiveWindow(const QString &itemKey, ReminderWindow *window);
    void removeActiveWindow(const QString &itemKey, ReminderWindow *window);
    void pruneState(const QSet<QString> &currentItemKeys, const QDateTime &now);

private:
    const AppointmentReader &m_reader;
    QHash<QString, QHash<int, QDateTime>> m_firedReminderUntil;
    QHash<QString, QDateTime> m_suppressedReminderUntil;
    QHash<QString, QList<QPointer<ReminderWindow>>> m_activeReminderWindows;
};

#endif // REMINDERCONTROLLER_H
