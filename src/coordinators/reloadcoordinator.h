#ifndef RELOADCOORDINATOR_H
#define RELOADCOORDINATOR_H

#include "eventoccurrences.h"
#include "calendarsnapshot.h"
#include "contactsnapshot.h"
#include "storageresult.h"

#include <QDate>
#include <QFutureWatcher>
#include <QObject>
#include <QTimer>

#include <atomic>

class EventReader;
class ContactService;
class TaskService;

class ReloadCoordinator : public QObject
{
    Q_OBJECT

public:
    struct CalendarReloadPayload
    {
        int generation = 0;
        QList<EventOccurrence> eventList;
        QList<TaskSnapshot> taskList;
        QList<ReadFailure> readFailures;
    };

    struct ContactReloadPayload
    {
        int generation = 0;
        QList<ContactSnapshot> contactList;
        QList<ReadFailure> readFailures;
    };

    ReloadCoordinator(const EventReader &eventReader,
                          const TaskService &taskService,
                          const ContactService &contactService,
                          QObject *parent = nullptr);
    ~ReloadCoordinator() override;

    void setCalendarWindow(const QDate &visibleStart, const QDate &visibleEnd, const QDate &today);
    void reloadCalendar();
    void reloadContacts();
    void reloadAll();

Q_SIGNALS:
    void calendarReloaded(const ReloadCoordinator::CalendarReloadPayload &payload);
    void contactsReloaded(const ReloadCoordinator::ContactReloadPayload &payload);
    void readFailures(const QList<ReadFailure> &readFailures);
    void todayAdvanced();

private:
    class CancellationToken
    {
    public:
        explicit CancellationToken(const std::atomic_bool &stopping)
            : m_stopping(&stopping)
        {}

        bool isCancellationRequested() const { return m_stopping && m_stopping->load(); }

    private:
        const std::atomic_bool *m_stopping = nullptr;
    };

    CalendarReloadPayload loadCalendarReloadPayload(int generation,
                                                    const QDate &visibleStart,
                                                    const QDate &visibleEnd,
                                                    const QDate &today,
                                                    const CancellationToken &cancellation) const;
    ContactReloadPayload loadContactReloadPayload(int generation, const CancellationToken &cancellation) const;
    void rollForwardTasks(const QList<TaskSnapshot> &tasks);
    bool stopping() const;

    const EventReader &m_eventReader;
    const TaskService &m_taskService;
    const ContactService &m_contactService;
    QFutureWatcher<CalendarReloadPayload> m_calendarReloadWatcher;
    QFutureWatcher<ContactReloadPayload> m_contactReloadWatcher;
    QTimer m_midnightTimer;
    QDate m_visibleStart;
    QDate m_visibleEnd;
    QDate m_today;
    bool m_calendarReloadPending = false;
    bool m_contactReloadPending = false;
    int m_calendarReloadGeneration = 0;
    int m_contactReloadGeneration = 0;
    std::atomic_bool m_stopping = false;
};

#endif // RELOADCOORDINATOR_H
