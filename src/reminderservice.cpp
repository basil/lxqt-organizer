#include "reminderservice.h"

#include "calendarsnapshot.h"
#include "collectiontypes.h"
#include "organizerapplicationcontext.h"
#include "reminderwindow.h"

#include <QPointer>
#include <QSoundEffect>
#include <QTimer>
#include <QUrl>

namespace {

constexpr int ReminderCatchUpSeconds = 5 * 60;
constexpr int ReminderLookAheadDays = 366;
constexpr int ReminderRefreshSeconds = 60;

QDateTime startOfMinute(const QDateTime &dateTime)
{
    if (!dateTime.isValid()) {
        return {};
    }
    return dateTime.addMSecs(-dateTime.time().msec()).addSecs(-dateTime.time().second());
}

QString appointmentSummary(const AppointmentOccurrence &appointment)
{
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    if (!display.summary.trimmed().isEmpty()) {
        return display.summary.trimmed();
    }
    return ReminderService::tr("(No title)");
}

} // namespace

ReminderService::ReminderService(OrganizerApplicationContext &context, QObject *parent)
    : QObject(parent)
    , m_context(context)
    , m_controller(context.appointmentReader())
    , m_checkTimer(new QTimer(this))
    , m_refreshTimer(new QTimer(this))
    , m_soundEffect(new QSoundEffect(this))
{
    m_soundEffect->setSource(QUrl(QStringLiteral("qrc:/sounds/window-attention.wav")));

    m_checkTimer->setInterval(1000);
    connect(m_checkTimer, &QTimer::timeout, this, &ReminderService::checkForReminders);

    m_refreshTimer->setInterval(ReminderRefreshSeconds * 1000);
    connect(m_refreshTimer, &QTimer::timeout, this, &ReminderService::refreshReminderOccurrences);
}

void ReminderService::start()
{
    if (m_started) {
        return;
    }

    m_started = true;
    refreshReminderOccurrences();
    m_checkTimer->start();
    m_refreshTimer->start();
}

void ReminderService::refreshNow()
{
    refreshReminderOccurrences();
    checkForReminders();
}

void ReminderService::setPlayAudioEnabled(bool enabled)
{
    m_playAudio = enabled;
}

void ReminderService::checkForReminders()
{
    if (m_refreshBaseDate != QDate::currentDate()) {
        refreshReminderOccurrences();
    }

    pruneReminderState();

    const QDateTime currentDateTime = QDateTime::currentDateTime();
    const QDateTime currentMinute = startOfMinute(currentDateTime);
    const QDateTime catchUpStart = currentMinute.addSecs(-ReminderCatchUpSeconds);

    for (const AppointmentOccurrence &occurrence : m_reminderAppointmentList) {
        const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(occurrence);
        if (collectionIgnoresAlarms(occurrence.ref.storage.collectionId)
                || !CalendarSnapshot::hasAppointmentSnapshot(occurrence)) {
            continue;
        }

        const QString itemKey = reminderItemKey(occurrence);
        const QDateTime suppressedUntil = m_controller.suppressedUntil(itemKey);
        if (suppressedUntil.isValid() && suppressedUntil > currentDateTime) {
            continue;
        }

        const QDateTime appointmentStart = occurrence.start;
        for (int alarmMinutes : display.alarmMinutes) {
            const QDateTime reminderDateTime = appointmentStart.addSecs(-(alarmMinutes * 60));
            const QDateTime reminderMinute = startOfMinute(reminderDateTime);
            const QDateTime firedUntil = m_controller.firedUntil(itemKey, alarmMinutes);
            if (firedUntil.isValid() && firedUntil > currentDateTime) {
                continue;
            }

            if (reminderMinute >= catchUpStart && reminderMinute <= currentMinute) {
                m_controller.markFiredUntil(itemKey,
                                           alarmMinutes,
                                           reminderMinute.addSecs(ReminderCatchUpSeconds + 60));
                showReminderWindow(occurrence, appointmentStart);
            }
        }
    }
}

void ReminderService::refreshReminderOccurrences()
{
    const QDate today = QDate::currentDate();
    m_refreshBaseDate = today;
    m_reminderAppointmentList = m_context.appointmentReader().appointmentOccurrencesInDateRange(
            today.addDays(-1),
            today.addDays(ReminderLookAheadDays));
    pruneReminderState();
}

void ReminderService::showReminderWindow(const AppointmentOccurrence &appointment, const QDateTime &appointmentStart)
{
    const QString itemKey = reminderItemKey(appointment);
    closeActiveReminderWindows(itemKey);

    ReminderWindow *window = new ReminderWindow(appointment, appointmentStart, m_locale);
    m_controller.addActiveWindow(itemKey, window);
    connect(window, &ReminderWindow::noMoreAlarmsRequested, this, [this, itemKey]() {
        m_controller.suppressFor(itemKey, QDateTime::currentDateTime().addSecs(60 * 60));
        closeActiveReminderWindows(itemKey);
    });
    connect(window, &QObject::destroyed, this, [this, itemKey, window]() {
        m_controller.removeActiveWindow(itemKey, window);
    });

    if (m_playAudio && m_soundEffect) {
        m_soundEffect->play();
    }

    window->show();
    window->raise();
    window->activateWindow();
}

void ReminderService::closeActiveReminderWindows(const QString &itemKey)
{
    const QList<QPointer<ReminderWindow>> windows = m_controller.activeWindows(itemKey);
    for (const QPointer<ReminderWindow> &window : windows) {
        if (!window.isNull()) {
            window->close();
        }
    }
}

void ReminderService::pruneReminderState()
{
    const QDateTime now = QDateTime::currentDateTime();
    QSet<QString> currentItemKeys;
    for (const AppointmentOccurrence &occurrence : m_reminderAppointmentList) {
        if (!occurrence.ref.storage.href.isEmpty()) {
            currentItemKeys.insert(reminderItemKey(occurrence));
        }
    }
    const QList<QString> activeItemKeys = m_controller.activeWindowKeys();
    for (const QString &itemKey : activeItemKeys) {
        if (!currentItemKeys.contains(itemKey)) {
            closeActiveReminderWindows(itemKey);
        }
    }
    m_controller.pruneState(currentItemKeys, now);
}

QString ReminderService::reminderItemKey(const AppointmentOccurrence &appointment) const
{
    QString id = appointment.ref.uid;
    if (id.isEmpty()) {
        id = !appointment.ref.storage.href.isEmpty()
                ? appointment.ref.storage.href
                : appointmentSummary(appointment);
    }
    const QString occurrenceId = appointment.ref.recurrenceId.isValid()
            ? appointment.ref.recurrenceId.toString(Qt::ISODateWithMs)
            : appointment.start.toString(Qt::ISODateWithMs);
    return QStringLiteral("%1|%2|%3|%4").arg(appointment.ref.storage.collectionId,
                                             appointment.ref.storage.href,
                                             id,
                                             occurrenceId);
}

bool ReminderService::collectionIgnoresAlarms(const QString &collectionId) const
{
    const std::shared_ptr<const CollectionCatalog> catalog = m_context.catalog();
    for (const Collection &collection : catalog->calendarList()) {
        if (collection.id == collectionId) {
            return collection.ignoreAlarms;
        }
    }
    return false;
}
