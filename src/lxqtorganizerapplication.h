/***************************************************************************
 *   Author Basil Crow                                                     *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/
#ifndef LXQTORGANIZERAPPLICATION_H
#define LXQTORGANIZERAPPLICATION_H

#include <LXQt/Application>

#include <QLockFile>
#include <QPointer>
#include <QScopedPointer>
#include <QVector>

class MainWindow;
class OrganizerApplicationContext;
class ReminderService;
class TrayIconController;

class LXQtOrganizerApplication : public LXQt::Application
{
    Q_OBJECT

public:
    LXQtOrganizerApplication(int &argc, char **argv);
    ~LXQtOrganizerApplication() override;

    bool init();
    bool shouldHideWindowToTray(MainWindow *window) const;
    void hideWindowToTray(MainWindow *window);

public Q_SLOTS:
    void newWindow();
    void activateWindow();
    void setTrayPreferenceEnabled(bool enabled);
    bool hasVisibleWindows() const;
    void toggleTrayWindowVisibility();
    void createAppointmentFromTray();
    void createTaskFromTray();
    void showUpcomingScheduleFromTray();
    void showPreferencesFromTray();
    void quitFromTray();

private:
    bool acquireFallbackInstanceLock();
    bool parseCommandLine();
    bool isTrayEffectivelyEnabled() const;
    void ensureReminderService();
    MainWindow *windowForTrayAction();
    void showWindow(MainWindow *window);
    void hideVisibleWindowsToTray();
    void updateTrayWindowAction();

    bool isPrimaryInstance_;
    bool explicitQuit_ = false;
    bool trayPreferenceEnabled_ = false;
    QScopedPointer<QLockFile> fallbackInstanceLock_;
    QScopedPointer<OrganizerApplicationContext> context_;
    QScopedPointer<ReminderService> reminderService_;
    QScopedPointer<TrayIconController> trayIconController_;
    QVector<QPointer<MainWindow>> windows_;
};

#endif // LXQTORGANIZERAPPLICATION_H
