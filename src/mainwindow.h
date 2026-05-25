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
#include <QDateTime>
#include <QHash>
#include <QFutureWatcher>
#include <QList>
#include <QLocale>
#include <QMainWindow>
#include <QPair>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTime>

#include <memory>

#include "calendarsnapshot.h"
#include "appointmentservice.h"
#include "collectionpicker.h"
#include "collectiontypes.h"
#include "contactsnapshot.h"
#include "holiday.h"
#include "printdialog.h"
#include "preferences.h"
#include "storageoperationresult.h"


namespace Ui {
class MainWindow;
}

class ContactModel;
class AppointmentReader;
class AppointmentService;
class CollectionCatalog;
class CollectionService;
class ContactService;
class DialogContact;
class OrganizerApplicationContext;
class QLabel;
class QCloseEvent;
class QKeyEvent;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTimer;
class CalendarController;
class ContactController;
class ProxyModelContacts;
class TaskController;
class TaskService;
class TaskListModel;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(OrganizerApplicationContext &context, QWidget *parent = nullptr);
    ~MainWindow();
    OrganizerApplicationContext &applicationContext();
    const CollectionService &collectionService() const;
    const AppointmentReader &appointmentReader() const;
    const AppointmentService &appointmentService() const;
    const TaskService &taskService() const;
    const ContactService &contactService() const;
    void createAppointmentFromTray();
    void createTaskFromTray();
    void showUpcomingScheduleFromTray();
    void showPreferencesFromTray();

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    //Data services
    OrganizerApplicationContext &m_applicationContext;
    const CollectionService &m_collectionService;
    const AppointmentReader &m_appointmentReader;
    const AppointmentService &m_appointmentService;
    const TaskService &m_taskService;
    const ContactService &m_contactService;
    std::unique_ptr<CalendarController> m_calendarController;
    std::unique_ptr<TaskController> m_taskController;
    std::unique_ptr<ContactController> m_contactController;

public:
    //Timers
    QTimer *midnightTimer;

    //Preferences default

    int playAudio=0;   

   //QLocale locale=QLocale::English;
   QLocale locale=QLocale::system();

    int applicationFontSize=14;
    Preferences currentPreferences;
    void SetPreferences();
    void SetAccounts();

    QList<AppointmentOccurrence> appointmentList;
    QList<TaskSnapshot> taskList;
    struct CalendarReloadPayload
    {
        int generation = 0;
        QList<AppointmentOccurrence> appointmentList;
        QList<TaskSnapshot> taskList;
        QList<ReadFailure> readFailures;
    };
    struct ContactReloadPayload
    {
        int generation = 0;
        QList<ContactSnapshot> contactList;
        QList<ReadFailure> readFailures;
    };

    void NewAppointment(const QTime &startTime = QTime(), const QTime &endTime = QTime(), bool startRepeating = false);
    void QuickAddTask(const QString &title);
    void NewTask();
    void EditTask(const TaskSnapshot &task);
    void UpdateAppointment(const AppointmentOccurrence &currentAppointment);
    void RescheduleAppointment(const AppointmentOccurrence &currentAppointment, const QTime &startTime, const QTime &endTime);
    void loadAppointments();
    void loadTasks();
    void rollForwardTasks();
    void reloadCalendarData();
    void refreshCalendarView();
    CalendarReloadPayload loadCalendarReloadPayload(const QDate &visibleStart,
                                                    const QDate &visibleEnd,
                                                    const QDate &today) const;
    void startCalendarReload();
    void applyCalendarReloadPayload(const CalendarReloadPayload &payload);
    ContactReloadPayload loadContactReloadPayload() const;
    void startContactReload();
    void applyContactReloadPayload(const ContactReloadPayload &payload);
    void refreshContactsView();
    void updateContactDependentViews();
    void refreshCollectionViews();
    void scheduleMidnightAdvance();
    void autoAdvanceToTodayAtMidnight();

    void updateTaskModel();

    QList<AppointmentOccurrence> getSortedDayList(QDate theDate);
    QList<TaskSnapshot> getVisibleTaskSnapshots() const;

    //Models
    TaskListModel *taskListModel;
    QSortFilterProxyModel *proxyModelTasks;
    QFutureWatcher<CalendarReloadPayload> *calendarReloadWatcher = nullptr;
    bool calendarReloadPending = false;
    int calendarReloadGeneration = 0;
    QFutureWatcher<ContactReloadPayload> *contactReloadWatcher = nullptr;
    bool contactReloadPending = false;
    int contactReloadGeneration = 0;
    QTimer *collectionFileRefreshTimer = nullptr;

    //Selected date
     QDate selectedDate;
     int selectedYear=2000;
     int selectedMonth=1;
     QLabel *selectedDateLabel;


    void renderMonthView();
    void setSelectedCalendarDate(const QDate &date);

   void SetApplicationFontSize(int fontsize);

    void increaseFont();
    void decreaseFont();
    void resetFont();

    //Helper methods
    QDate CalculateEaster(int year);
    void checkForBirthdaysNextSevenDays();
    void checkAppointmentsNextSevenDays();
    PrintRequest makePrintRequest(const PrintOptions &options);
    PrintListingRequest makeContactsPrintRequest();
    void printListingReport(PrintListingRequest request, PrintDialog::OutputMode defaultOutputMode);
    void printCalendar(PrintDialog::OutputMode defaultOutputMode);
    void printCurrentView(PrintDialog::OutputMode defaultOutputMode);

    //Navigation
    void gotoNextMonth();
    void gotoPreviousMonth();
    void gotoToday();
    bool moveSelectedDateBy(int days);
    bool hasSelectedCalendarItem() const;
    bool selectAdjacentCalendarItem(int delta);
    bool editSelectedCalendarItem();
    bool toggleSelectedCalendarItemCompleted();
    bool deleteSelectedCalendarItem();
    void clearSelectedCalendarItem();
    bool handleCalendarKeyPress(QKeyEvent *event);

    QList<Holiday> holidayList;
    void AddHolidaysToHolidayList(int year);

    ContactSnapshot selectedContact;

    ContactModel *contactModel;
    ProxyModelContacts *proxyModelContacts;

    void NewContact();
    void UpdateContact(const ContactSnapshot &currentContact);
    void updateContactModel();

    QList<ContactSnapshot> contactList;

    //flags
    bool flagShowBirthdays=true;
    bool flagShowHolidays =true;
    bool flagQuickView=false;
    bool flagDayListVisible=true;


    //Export Import
    void ExportContactsXML();
    void ImportContactsXML();
    void ExportAppointmentsXML();
    void ImportAppointmentsXML();
    void configureContactDialog(DialogContact &contactDialog,
                                const QString &title,
                                const CollectionSelection &collectionSelection) const;
    QString chooseWritableCollection(CollectionKind kind, const QString &purpose, bool *ok);
    CollectionSelection writableCollectionSelection(CollectionKind kind,
                                                    const QString &currentCollectionId = QString(),
                                                    bool preferSelectedCollection = true) const;
    void warnReadOnlyCollection(CollectionKind kind);
    QString storageFailureDetail(StorageStatus status) const;
    void showReadFailuresStatus(const QList<ReadFailure> &readFailures) const;
    QString operationFailureMessage(const QString &operation, const QString &item, StorageStatus status) const;
    QString moveFailureMessage(const QString &item, const MoveOutcome &result) const;
    QString appointmentSaveFailureMessage(const QString &item, const AppointmentSaveResult &result) const;
    QString importFailureMessage(const QString &items, int failed, StorageStatus status) const;
    QString collectionDisplayName(CollectionKind kind, const QString &collectionId) const;
    CollectionSummary collectionSummary(CollectionKind kind, const QString &collectionId) const;
    bool collectionForId(CollectionKind kind, const QString &collectionId, Collection *collection) const;
    void editDiscoveredCollectionMetadata(CollectionKind kind, const QString &collectionId);
    bool isCalendarCollectionVisible(const QString &collectionId) const;
    bool isContactCollectionVisible(const QString &collectionId) const;
    bool editTaskInDialog(TaskSnapshot *task,
                          const QString &windowTitle,
                          const QList<QPair<QString, QString>> &collectionOptions,
                          int currentCollectionIndex,
                          QString *collectionId);
    void copyAppointmentToClipboard(const AppointmentOccurrence &appointment, bool cut);
    void copySelectedAppointmentToClipboard(bool cut);
    bool pasteAppointmentFromClipboard(const QDate &date, const QTime &startTime = QTime());
    bool deleteAppointmentWithPrompt(const AppointmentOccurrence &appointment);
    bool deleteAppointmentAfterCut(const AppointmentOccurrence &appointment);
    bool setAppointmentCompleted(const AppointmentOccurrence &appointment, bool completed);
    bool deleteSelectedTaskWithPrompt();
    void updateCollectionActionState();
    void updateClipboardActionState();
    void updateStatusItemCount();
    void updateStatusSelectedDate();
    TaskSnapshot selectedTaskSnapshot() const;
    ContactSnapshot selectedContactFromView(bool *hasSelection) const;
    ContactSnapshot selectedContactFromView() const;
    ContactSnapshot selectedContactFromView(const QString &emptySelectionMessage, bool *hasSelection);
    QString selectedAppointmentStatusText(const AppointmentOccurrence &appointment) const;
    QString selectedTaskStatusText(const TaskSnapshot &task) const;
    QString selectedContactStatusText(const ContactSnapshot &contact) const;
    void setupSidePanel();
    void setSidePanelVisible(bool visible);
    void updateSidePanelContent();
    void setContactDetailsVisible(bool visible);
    void updateViewToggleAction();
    void showCurrentFindBar();
    void updateFindBarVisibility();
    void hideFindBar();
    void findInCurrentTab(bool forward);
    bool findAppointment(const QString &needle, bool forward);
    bool findContact(const QString &needle, bool forward);
    bool contactRowMatches(int sourceRow, const QString &needleLower) const;

    QString selectedSidePanelKey;
    QStandardItemModel *sidePanelModel = nullptr;
    QByteArray sidePanelSplitterState;
    QByteArray calendarSplitterState;
    QSet<QString> hiddenCalendarCollectionIds;
    QSet<QString> hiddenContactCollectionIds;
    bool findVisible=false;
    AppointmentOccurrence clipboardAppointment;
    bool clipboardAppointmentCut=false;

Q_SIGNALS:
    void trayPreferenceChanged(bool enabled);
    void reminderAudioPreferenceChanged(bool enabled);
    void reminderDataChanged();


private Q_SLOTS:

    void on_actionExit_triggered();

    void on_actionNew_Window_triggered();

    void on_actionClose_Window_triggered();

    void on_actionNew_Appointment_triggered();

    void on_actionNew_Task_triggered();

    void on_listViewDay_doubleClicked(const QModelIndex &index);

    void on_actionUpcoming_Schedule_triggered();

    void on_actionNew_Contact_triggered();

    void on_actionDelete_triggered();

    void on_actionCut_triggered();

    void on_actionCopy_triggered();

    void on_actionPaste_triggered();

    void on_actionFind_triggered();

    void on_actionAbout_triggered();

    void on_tableViewContacts_clicked(const QModelIndex &index);

    void on_actionMail_To_triggered();

    void on_actionQuick_Full_View_triggered();

    void on_tableViewContacts_doubleClicked(const QModelIndex &index);

    void on_actionNext_Month_triggered();

    void on_actionPrevious_Month_triggered();

    void on_actionToday_triggered();

    void on_actionCheck_For_Birthdays_triggered();

    void on_actionShow_Birthdays_triggered();

    void on_actionShow_Holidays_triggered();

    void on_actionExport_Appointments_triggered();

    void on_actionImport_Appointments_triggered();

    void on_actionExport_Contacts_triggered();

    void on_actionImport_Contacts_triggered();

    void on_actionPreferences_triggered();

    void on_actionAccounts_triggered();

    void on_actionRefresh_triggered();

    void on_actionIncrease_Font_triggered();

    void on_actionDecrease_Font_triggered();

    void on_actionReset_Font_triggered();

    void on_actionSide_Panel_triggered(bool checked);

    void on_actionPrint_triggered();

private:
    Ui::MainWindow *ui;
    void loadSettings();
    void saveSettings();
};

#endif // MAINWINDOW_H
