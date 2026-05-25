#include "trayiconcontroller.h"

#include "lxqtorganizerapplication.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

TrayIconController::TrayIconController(LXQtOrganizerApplication &application)
    : QObject(&application)
    , m_application(application)
    , m_icon(new QSystemTrayIcon(this))
    , m_menu(new QMenu)
{
    m_icon->setIcon(QIcon::fromTheme(QStringLiteral("lxqt-organizer")));
    m_icon->setToolTip(tr("LXQt Organizer"));

    m_showHideAction = m_menu->addAction(tr("Show Organizer"), &m_application, &LXQtOrganizerApplication::toggleTrayWindowVisibility);
    m_menu->addSeparator();
    m_menu->addAction(QIcon::fromTheme(QStringLiteral("appointment-new")), tr("New Appointment"), &m_application, &LXQtOrganizerApplication::createAppointmentFromTray);
    m_menu->addAction(tr("New Task"), &m_application, &LXQtOrganizerApplication::createTaskFromTray);
    m_menu->addAction(tr("Upcoming Schedule"), &m_application, &LXQtOrganizerApplication::showUpcomingScheduleFromTray);
    m_menu->addAction(QIcon::fromTheme(QStringLiteral("preferences-system")), tr("Preferences"), &m_application, &LXQtOrganizerApplication::showPreferencesFromTray);
    m_menu->addSeparator();
    m_menu->addAction(QIcon::fromTheme(QStringLiteral("application-exit")), tr("Quit"), &m_application, &LXQtOrganizerApplication::quitFromTray);

    m_icon->setContextMenu(m_menu.data());
    connect(m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            m_application.toggleTrayWindowVisibility();
        }
    });
}

TrayIconController::~TrayIconController()
{
    if (m_icon) {
        m_icon->hide();
    }
}

bool TrayIconController::isAvailable() const
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

bool TrayIconController::isEnabled() const
{
    return m_enabled;
}

void TrayIconController::setEnabled(bool enabled)
{
    const bool effectiveEnabled = enabled && isAvailable();
    if (m_enabled == effectiveEnabled) {
        updateWindowAction();
        return;
    }

    m_enabled = effectiveEnabled;
    if (m_enabled) {
        updateWindowAction();
        m_icon->show();
    } else {
        m_icon->hide();
    }
}

void TrayIconController::updateWindowAction()
{
    if (!m_showHideAction) {
        return;
    }

    m_showHideAction->setText(m_application.hasVisibleWindows()
            ? tr("Hide Organizer")
            : tr("Show Organizer"));
}
