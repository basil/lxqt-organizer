#include "reloadcoordinator.h"

#include "eventreader.h"
#include "contactservice.h"
#include "futurewatcher.h"
#include "taskservice.h"

#include <QDateTime>
#include <QDebug>
#include <QTimeZone>

#include <QtConcurrent/QtConcurrent>

namespace {

bool sameOccurrence(const EventOccurrence &first, const EventOccurrence &second)
{
    return first.ref.storage.collectionId == second.ref.storage.collectionId &&
           first.ref.storage.href == second.ref.storage.href && first.ref.uid == second.ref.uid &&
           first.start == second.start;
}

bool sameReadFailure(const ReadFailure &first, const ReadFailure &second)
{
    return first.storage.collectionId == second.storage.collectionId && first.storage.href == second.storage.href &&
           first.status == second.status;
}

void appendUniqueReadFailures(QList<ReadFailure> &target, const QList<ReadFailure> &source)
{
    for (const ReadFailure &failure : source)
    {
        if (!failure.isFailure())
        {
            continue;
        }

        bool found = false;
        for (const ReadFailure &existing : std::as_const(target))
        {
            if (sameReadFailure(existing, failure))
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            target.append(failure);
        }
    }
}

void appendUniqueEventOccurrences(QList<EventOccurrence> &target,
                                        const QList<EventOccurrence> &source)
{
    for (const EventOccurrence &event : source)
    {
        bool found = false;
        for (const EventOccurrence &existing : std::as_const(target))
        {
            if (sameOccurrence(existing, event))
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            target.append(event);
        }
    }
}

} // namespace

ReloadCoordinator::ReloadCoordinator(const EventReader &eventReader,
                                             const TaskService &taskService,
                                             const ContactService &contactService,
                                             QObject *parent)
    : QObject(parent)
    , m_eventReader(eventReader)
    , m_taskService(taskService)
    , m_contactService(contactService)
{
    m_midnightTimer.setSingleShot(true);
    connect(&m_midnightTimer, &QTimer::timeout, this, [this]() {
        const QDate today = QDate::currentDate();
        if (m_today != today)
        {
            m_today = today;
            Q_EMIT todayAdvanced();
            reloadCalendar();
        }
        const QDateTime now = QDateTime::currentDateTime();
        const QDateTime nextMidnight(QDate::currentDate().addDays(1), QTime(0, 0), QTimeZone::systemTimeZone());
        m_midnightTimer.start(static_cast<int>(qMax<qint64>(1000, now.msecsTo(nextMidnight))));
    });
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime nextMidnight(QDate::currentDate().addDays(1), QTime(0, 0), QTimeZone::systemTimeZone());
    m_midnightTimer.start(static_cast<int>(qMax<qint64>(1000, now.msecsTo(nextMidnight))));

    connect(&m_calendarReloadWatcher, &QFutureWatcher<CalendarReloadPayload>::finished, this, [this]() {
        const CalendarReloadPayload payload = m_calendarReloadWatcher.result();
        if (!stopping() && payload.generation == m_calendarReloadGeneration)
        {
            Q_EMIT calendarReloaded(payload);
            rollForwardTasks(payload.taskList);
            if (!payload.readFailures.isEmpty())
            {
                Q_EMIT readFailures(payload.readFailures);
            }
        }
        if (!stopping() && m_calendarReloadPending)
        {
            m_calendarReloadPending = false;
            reloadCalendar();
        }
    });

    connect(&m_contactReloadWatcher, &QFutureWatcher<ContactReloadPayload>::finished, this, [this]() {
        const ContactReloadPayload payload = m_contactReloadWatcher.result();
        if (!stopping() && payload.generation == m_contactReloadGeneration)
        {
            Q_EMIT contactsReloaded(payload);
            if (!payload.readFailures.isEmpty())
            {
                Q_EMIT readFailures(payload.readFailures);
            }
        }
        if (!stopping() && m_contactReloadPending)
        {
            m_contactReloadPending = false;
            reloadContacts();
        }
    });
}

ReloadCoordinator::~ReloadCoordinator()
{
    m_stopping.store(true);
    m_calendarReloadPending = false;
    m_contactReloadPending = false;
    m_midnightTimer.stop();
    disconnect(&m_calendarReloadWatcher, nullptr, this, nullptr);
    disconnect(&m_contactReloadWatcher, nullptr, this, nullptr);
    if (m_calendarReloadWatcher.isRunning())
    {
        qInfo() << "Waiting for calendar reload job during shutdown";
        m_calendarReloadWatcher.waitForFinished();
    }
    if (m_contactReloadWatcher.isRunning())
    {
        qInfo() << "Waiting for contact reload job during shutdown";
        m_contactReloadWatcher.waitForFinished();
    }
}

void ReloadCoordinator::setCalendarWindow(const QDate &visibleStart, const QDate &visibleEnd, const QDate &today)
{
    const bool dayChanged = m_today.isValid() && today.isValid() && m_today != today;
    m_visibleStart = visibleStart;
    m_visibleEnd = visibleEnd;
    m_today = today;
    if (dayChanged)
    {
        Q_EMIT todayAdvanced();
    }
}

void ReloadCoordinator::reloadCalendar()
{
    if (stopping())
    {
        return;
    }
    ++m_calendarReloadGeneration;
    if (m_calendarReloadWatcher.isRunning())
    {
        m_calendarReloadPending = true;
        return;
    }

    const int generation = m_calendarReloadGeneration;
    const QDate visibleStart = m_visibleStart;
    const QDate visibleEnd = m_visibleEnd;
    const QDate today = m_today.isValid() ? m_today : QDate::currentDate();
    m_calendarReloadWatcher.setFuture(QtConcurrent::run([this, generation, visibleStart, visibleEnd, today]() {
        return loadCalendarReloadPayload(generation, visibleStart, visibleEnd, today, CancellationToken(m_stopping));
    }));
}

void ReloadCoordinator::reloadContacts()
{
    if (stopping())
    {
        return;
    }
    ++m_contactReloadGeneration;
    if (m_contactReloadWatcher.isRunning())
    {
        m_contactReloadPending = true;
        return;
    }

    const int generation = m_contactReloadGeneration;
    m_contactReloadWatcher.setFuture(QtConcurrent::run(
        [this, generation]() { return loadContactReloadPayload(generation, CancellationToken(m_stopping)); }));
}

void ReloadCoordinator::reloadAll()
{
    reloadCalendar();
    reloadContacts();
}

ReloadCoordinator::CalendarReloadPayload
ReloadCoordinator::loadCalendarReloadPayload(int generation,
                                                 const QDate &visibleStart,
                                                 const QDate &visibleEnd,
                                                 const QDate &today,
                                                 const CancellationToken &cancellation) const
{
    CalendarReloadPayload payload;
    payload.generation = generation;
    const auto stopRequested = [&cancellation]() { return cancellation.isCancellationRequested(); };
    if (cancellation.isCancellationRequested())
    {
        return payload;
    }
    if (visibleStart.isValid() && visibleEnd.isValid())
    {
        QList<ReadFailure> rangeReadFailures;
        appendUniqueEventOccurrences(payload.eventList,
                                           m_eventReader.eventOccurrencesInDateRange(
                                               visibleStart, visibleEnd, &rangeReadFailures, stopRequested));
        appendUniqueReadFailures(payload.readFailures, rangeReadFailures);
    }

    QList<ReadFailure> todayReadFailures;
    if (cancellation.isCancellationRequested())
    {
        return payload;
    }
    appendUniqueEventOccurrences(payload.eventList,
                                       m_eventReader.eventOccurrencesInDateRange(
                                           today, today.addDays(1), &todayReadFailures, stopRequested));
    appendUniqueReadFailures(payload.readFailures, todayReadFailures);

    QList<ReadFailure> taskReadFailures;
    if (cancellation.isCancellationRequested())
    {
        return payload;
    }
    payload.taskList = m_taskService.taskSnapshots(&taskReadFailures, stopRequested);
    appendUniqueReadFailures(payload.readFailures, taskReadFailures);
    return payload;
}

ReloadCoordinator::ContactReloadPayload
ReloadCoordinator::loadContactReloadPayload(int generation, const CancellationToken &cancellation) const
{
    ContactReloadPayload payload;
    payload.generation = generation;
    if (cancellation.isCancellationRequested())
    {
        return payload;
    }
    payload.contactList = m_contactService.contactSnapshots(
        &payload.readFailures, [&cancellation]() { return cancellation.isCancellationRequested(); });
    return payload;
}

void ReloadCoordinator::rollForwardTasks(const QList<TaskSnapshot> &tasks)
{
    if (stopping())
    {
        return;
    }
    const QDate today = QDate::currentDate();
    for (const QFuture<TaskService::TaskSaveResult> &future : m_taskService.rollForwardOverdueTasksAsync(tasks, today))
    {
        FutureWatcher::watch(this, future, [this](const TaskService::TaskSaveResult &saveResult) {
            if (saveResult.isOk())
            {
                reloadCalendar();
            }
        });
    }
}

bool ReloadCoordinator::stopping() const
{
    return m_stopping.load();
}
