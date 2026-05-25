#ifndef TRAYICONCONTROLLER_H
#define TRAYICONCONTROLLER_H

#include <QObject>
#include <QScopedPointer>

class QAction;
class QMenu;
class QSystemTrayIcon;
class LXQtOrganizerApplication;

class TrayIconController : public QObject
{
    Q_OBJECT

public:
    explicit TrayIconController(LXQtOrganizerApplication &application);
    ~TrayIconController() override;

    bool isAvailable() const;
    bool isEnabled() const;
    void setEnabled(bool enabled);
    void updateWindowAction();

private:
    LXQtOrganizerApplication &m_application;
    QSystemTrayIcon *m_icon = nullptr;
    QScopedPointer<QMenu> m_menu;
    QAction *m_showHideAction = nullptr;
    bool m_enabled = false;
};

#endif // TRAYICONCONTROLLER_H
