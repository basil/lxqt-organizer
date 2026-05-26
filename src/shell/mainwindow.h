/***************************************************************************
 *   Author Alan Crispin aka. crispina                 *
 *   crispinalan@gmail.com                                                    *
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
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QLocale>
#include <QMainWindow>
#include <QString>

#include <memory>

#include "calendarsnapshot.h"
#include "eventservice.h"
#include "collectionpicker.h"
#include "collectiontypes.h"
#include "reloadcoordinator.h"
#include "fontsizecontroller.h"
#include "preferencescontroller.h"
#include "contactsnapshot.h"
#include "preferences.h"
#include "storageresult.h"
#include "windowcontext.h"


namespace Ui {
class MainWindow;
}

class ContactsPane;
class ContactsPaneController;
class EventReader;
class EventService;
class CollectionCatalog;
class CollectionService;
class ContactService;
class ApplicationContext;
class QLabel;
class QCloseEvent;
class QKeyEvent;
class CalendarPane;
class CalendarPaneController;
class TaskService;
class ActionRouter;
class StatusBarPresenter;
class MainWindowComposer;
class WindowSettingsStore;

class MainWindow : public QMainWindow, public WindowContext
{
    Q_OBJECT

public:
    explicit MainWindow(ApplicationContext &context,
                        FontSizeController &fontSizeController,
                        QWidget *parent = nullptr);
    ~MainWindow();
    ApplicationContext &applicationContext();
    const CollectionService &collectionService() const;
    const EventReader &eventReader() const;
    const EventService &eventService() const;
    const TaskService &taskService() const;
    const ContactService &contactService() const;
    PreferencesController *preferencesController() const;
    ReloadCoordinator *dataReloadCoordinator() const;

    QLocale currentLocale() const override;
    CollectionSummary collectionSummary(CollectionKind kind, const QString &collectionId) const override;
    bool contactCollectionVisible(const QString &collectionId) const override;
    QList<ContactSnapshot> visibleContacts() const override;
    QDate selectedDate() const override;
    void calendarDataChanged() override;
    void contactsDataChanged() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    friend class MainWindowComposer;
    void composeWindow();

    // Data services
    ApplicationContext &m_applicationContext;
    const CollectionService &m_collectionService;
    const EventReader &m_eventReader;
    const EventService &m_eventService;
    const TaskService &m_taskService;
    const ContactService &m_contactService;
    std::unique_ptr<WindowSettingsStore> m_windowSettingsStore;
    std::unique_ptr<PreferencesController> m_preferencesController;
    std::unique_ptr<ReloadCoordinator> m_reloadCoordinator;
    FontSizeController *m_fontSizeController = nullptr;
    std::unique_ptr<ActionRouter> m_actionsController;
    std::unique_ptr<StatusBarPresenter> m_statusPresenter;
    CalendarPane *m_calendarPane = nullptr;
    std::unique_ptr<CalendarPaneController> m_calendarPaneController;
    ContactsPane *m_contactsPane = nullptr;
    std::unique_ptr<ContactsPaneController> m_contactsPaneController;

private:
    void setPreferences();

    void reloadCalendarData();
    void refreshCalendarView();
    void refreshContactsView();
    void refreshCollectionViews();

    QDate selectedCalendarDate() const;
    void setSelectedCalendarDate(const QDate &date);

    void setApplicationFontSize(int fontsize);

    void increaseFont();
    void decreaseFont();
    void resetFont();

    bool handleCalendarKeyPress(QKeyEvent *event);

    void updateContactModel();

    CollectionSelection writableCollectionSelection(CollectionKind kind,
                                                    const QString &currentCollectionId = QString()) const;
    void updateCollectionActionState();
    void updateActiveActionState();
    void updateStatusItemCount();
    void updateStatusSelectedDate();
    void setContactDetailsVisible(bool visible);
    void updateViewToggleAction();

    QByteArray m_calendarSplitterState;
private Q_SLOTS:

    void on_actionExit_triggered();

    void on_actionNew_Window_triggered();

    void on_actionClose_Window_triggered();

    void on_actionAbout_triggered();

    void on_actionQuick_Full_View_triggered();

    void on_actionNext_Month_triggered();

    void on_actionPrevious_Month_triggered();

    void on_actionToday_triggered();

    void on_actionPreferences_triggered();

    void on_actionIncrease_Font_triggered();

    void on_actionDecrease_Font_triggered();

    void on_actionReset_Font_triggered();

private:
    Ui::MainWindow *m_ui;
    void loadSettings();
    void saveSettings();
};

#endif // MAINWINDOW_H
