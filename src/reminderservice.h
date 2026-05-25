#ifndef REMINDERSERVICE_H
#define REMINDERSERVICE_H

#include "appointmentoccurrences.h"
#include "remindercontroller.h"

#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QObject>
#include <QSet>

class OrganizerApplicationContext;
class QSoundEffect;
class QTimer;

class ReminderService : public QObject
{
    Q_OBJECT

public:
    explicit ReminderService(OrganizerApplicationContext &context, QObject *parent = nullptr);

    void start();
    void refreshNow();
    void setPlayAudioEnabled(bool enabled);

private:
    void checkForReminders();
    void refreshReminderOccurrences();
    void showReminderWindow(const AppointmentOccurrence &appointment, const QDateTime &appointmentStart);
    void closeActiveReminderWindows(const QString &itemKey);
    void pruneReminderState();
    QString reminderItemKey(const AppointmentOccurrence &appointment) const;
    bool collectionIgnoresAlarms(const QString &collectionId) const;

    OrganizerApplicationContext &m_context;
    ReminderController m_controller;
    QTimer *m_checkTimer = nullptr;
    QTimer *m_refreshTimer = nullptr;
    QSoundEffect *m_soundEffect = nullptr;
    QLocale m_locale = QLocale::system();
    QList<AppointmentOccurrence> m_reminderAppointmentList;
    QDate m_refreshBaseDate;
    bool m_playAudio = true;
    bool m_started = false;
};

#endif // REMINDERSERVICE_H
