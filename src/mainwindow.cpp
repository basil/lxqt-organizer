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

#include "mainwindow.h"
#include "ui_aboutdialog.h"
#include "ui_collectionmetadatadialog.h"
#include "ui_mainwindow.h"

#include "appointmentoccurrences.h"
#include "calendareditormapper.h"
#include "calendarcontroller.h"
#include "calendarutils.h"
#include "collectionutils.h"
#include "contactcontroller.h"
#include "contacteditormapper.h"
#include "contactmodel.h"
#include "contactobjectutils.h"
#include "contactutils.h"
#include "daytimelinewidget.h"
#include "dialogaccounts.h"
#include "dialogappointment.h"
#include "dialogcontact.h"
#include "dialogpreferences.h"
#include "dialogtask.h"
#include "dialogupcomingbirthdays.h"
#include "dialogupcomingschedule.h"
#include "lxqtorganizerapplication.h"
#include "printdialog.h"
#include "printoutput.h"
#include "printrenderer.h"
#include "reportbuilder.h"
#include "monthcalendarwidget.h"
#include "organizerapplicationcontext.h"
#include "organizerimportexport.h"
#include "sidepaneldelegate.h"
#include "proxymodelcontacts.h"
#include "taskcontroller.h"
#include "tasklistmodel.h"

#include <LXQt/Settings>

#include <QPainter>
#include <QDateTime>
#include <QAbstractButton>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDomDocument>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTextBrowser>
#include <QTimeZone>
#include <QTimer>
#include <QTreeView>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <QtConcurrent/QtConcurrent>

#include <libfm-qt6/colorbutton.h>

#include <algorithm>
#include <type_traits>
#include <utility>

namespace {

QString collectionSourceTitle(const CollectionSource &source)
{
    return source.displayName.isEmpty() ? source.id : source.displayName;
}

QList<Collection> collectionsForSource(const CollectionSource &source, const QList<Collection> &collections)
{
    QList<Collection> matches;
    for (const Collection &collection : collections) {
        if (collection.sourceId == source.id
                && collection.discovered == (source.type == CollectionSourceType::Discover)) {
            matches.append(collection);
        }
    }
    return matches;
}

QDate firstDateOfMonth(int year, int month)
{
    return QDate(year, month, 1);
}

QDate lastDateOfMonth(int year, int month)
{
    const QDate first = firstDateOfMonth(year, month);
    return first.isValid() ? first.addMonths(1).addDays(-1) : QDate();
}

bool sameOccurrence(const AppointmentOccurrence &first, const AppointmentOccurrence &second)
{
    return first.ref.storage.collectionId == second.ref.storage.collectionId
            && first.ref.storage.href == second.ref.storage.href
            && first.ref.uid == second.ref.uid
            && first.start == second.start
            && first.ref.recurrenceId == second.ref.recurrenceId;
}

bool sameTask(const TaskSnapshot &first, const TaskSnapshot &second)
{
    return first.storage.collectionId == second.storage.collectionId
            && first.storage.href == second.storage.href
            && first.uid == second.uid;
}

bool taskOccursOn(const TaskSnapshot &task, const QDate &date)
{
    if (task.todo.isNull() || !date.isValid() || !task.todo->hasDueDate()) {
        return false;
    }
    if (task.todo->recurs()) {
        return task.todo->recursOn(date, QTimeZone::systemTimeZone());
    }
    return task.todo->dtDue().date() == date;
}

bool operationSucceeded(StorageStatus status)
{
    return status == StorageStatus::Ok;
}

bool sameReadFailure(const ReadFailure &first, const ReadFailure &second)
{
    return first.storage.collectionId == second.storage.collectionId
            && first.storage.href == second.storage.href
            && first.status == second.status;
}

void appendUniqueReadFailures(QList<ReadFailure> &target, const QList<ReadFailure> &source)
{
    for (const ReadFailure &failure : source) {
        if (!failure.isFailure()) {
            continue;
        }

        bool found = false;
        for (const ReadFailure &existing : std::as_const(target)) {
            if (sameReadFailure(existing, failure)) {
                found = true;
                break;
            }
        }
        if (!found) {
            target.append(failure);
        }
    }
}

QTime taskSortTime(const TaskSnapshot &task)
{
    if (task.todo.isNull() || !task.todo->hasDueDate()) {
        return QTime(23, 59);
    }
    const QTime dueTime = task.todo->dtDue(true).time();
    return dueTime.isValid() ? dueTime : QTime(23, 59);
}

void appendUniqueAppointmentOccurrences(QList<AppointmentOccurrence> &target,
                                        const QList<AppointmentOccurrence> &source)
{
    for (const AppointmentOccurrence &appointment : source) {
        bool found = false;
        for (const AppointmentOccurrence &existing : std::as_const(target)) {
            if (sameOccurrence(existing, appointment)) {
                found = true;
                break;
            }
        }
        if (!found) {
            target.append(appointment);
        }
    }
}

bool appointmentStartsBefore(const AppointmentOccurrence &first, const AppointmentOccurrence &second)
{
    return first.start.time() < second.start.time();
}

bool calendarItemMatchesText(const CalendarObjectDisplaySummary &item, const QString &needleLower)
{
    for (const QString &text : item.searchableText) {
        if (text.toLower().contains(needleLower)) {
            return true;
        }
    }

    return false;
}

bool canEditStoredAppointment(const AppointmentOccurrence &appointment)
{
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    return CalendarSnapshot::hasAppointmentSnapshot(appointment)
            && !display.recurs
            && !display.hasRecurrenceId
            && !appointment.ref.recurrenceId.isValid();
}

bool isRecurringAppointmentOccurrence(const AppointmentOccurrence &appointment)
{
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    return CalendarSnapshot::hasAppointmentSnapshot(appointment)
            && (display.recurs
                || display.hasRecurrenceId
                || appointment.ref.recurrenceId.isValid());
}

bool isConcreteRecurringAppointmentOccurrence(const AppointmentOccurrence &appointment)
{
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    return CalendarSnapshot::hasAppointmentSnapshot(appointment)
            && (display.hasRecurrenceId
                || appointment.ref.recurrenceId.isValid());
}

bool isThisAndFutureException(const AppointmentOccurrence &appointment)
{
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    return CalendarSnapshot::hasAppointmentSnapshot(appointment)
            && display.hasRecurrenceId
            && display.thisAndFuture;
}

bool isThisAndFutureAnchorOccurrence(const AppointmentOccurrence &appointment)
{
    if (!isThisAndFutureException(appointment) || !appointment.ref.recurrenceId.isValid()) {
        return false;
    }
    const QDateTime eventRecurrenceId = CalendarSnapshot::appointmentDisplaySnapshot(appointment).eventRecurrenceId;
    if (eventRecurrenceId == appointment.ref.recurrenceId) {
        return true;
    }
    return eventRecurrenceId.date() == appointment.ref.recurrenceId.date()
            && eventRecurrenceId.time() == appointment.ref.recurrenceId.time();
}

QString appointmentSummary(const AppointmentOccurrence &appointment)
{
    return CalendarSnapshot::appointmentDisplaySnapshot(appointment).summary;
}

QUrl occurrenceUrl(const AppointmentOccurrence &appointment)
{
    return CalendarSnapshot::appointmentDisplaySnapshot(appointment).url;
}

QString appointmentAttachmentUri(const AppointmentOccurrence &appointment)
{
    return CalendarSnapshot::appointmentDisplaySnapshot(appointment).attachmentUri;
}

QUrl openableUrlFromText(const QString &text, bool preferLocalFile)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    const QUrl url(trimmed);
    if (url.isValid() && !url.scheme().isEmpty()) {
        return url;
    }
    if (preferLocalFile) {
        return QUrl::fromLocalFile(trimmed);
    }
    return QUrl::fromUserInput(trimmed);
}

QString recurrenceFrequencyText(CalendarUtils::RecurrenceFrequency frequency, int interval)
{
    const int normalizedInterval = qMax(1, interval);
    if (normalizedInterval == 1) {
        switch (frequency) {
        case CalendarUtils::RecurrenceFrequency::Daily:
            return MainWindow::tr("Repeats daily");
        case CalendarUtils::RecurrenceFrequency::Weekly:
            return MainWindow::tr("Repeats weekly");
        case CalendarUtils::RecurrenceFrequency::Monthly:
            return MainWindow::tr("Repeats monthly");
        case CalendarUtils::RecurrenceFrequency::Yearly:
            return MainWindow::tr("Repeats yearly");
        }
    }

    switch (frequency) {
    case CalendarUtils::RecurrenceFrequency::Daily:
        return MainWindow::tr("Repeats every %n day(s)", nullptr, normalizedInterval);
    case CalendarUtils::RecurrenceFrequency::Weekly:
        return MainWindow::tr("Repeats every %n week(s)", nullptr, normalizedInterval);
    case CalendarUtils::RecurrenceFrequency::Monthly:
        return MainWindow::tr("Repeats every %n month(s)", nullptr, normalizedInterval);
    case CalendarUtils::RecurrenceFrequency::Yearly:
        return MainWindow::tr("Repeats every %n year(s)", nullptr, normalizedInterval);
    }

    return MainWindow::tr("Repeats");
}

QString recurrenceEndText(const CalendarUtils::RecurrenceRule &rule, const QLocale &locale)
{
    switch (rule.endMode) {
    case CalendarUtils::RecurrenceEndMode::OnDate:
        if (rule.endDate.isValid()) {
            return MainWindow::tr("ends on %1").arg(locale.toString(rule.endDate, QLocale::ShortFormat));
        }
        return MainWindow::tr("ends on a date");
    case CalendarUtils::RecurrenceEndMode::AfterCount:
        return MainWindow::tr("ends after %n occurrence(s)", nullptr, qMax(1, rule.count));
    case CalendarUtils::RecurrenceEndMode::Never:
        return MainWindow::tr("does not end");
    }

    return QString();
}

QString recurrenceStatusText(const CalendarUtils::RecurrenceRule &rule, const QLocale &locale)
{
    if (!rule.repeats) {
        return MainWindow::tr("Does not repeat");
    }

    const QString endText = recurrenceEndText(rule, locale);
    return endText.isEmpty()
            ? recurrenceFrequencyText(rule.frequency, rule.interval)
            : MainWindow::tr("%1, %2").arg(recurrenceFrequencyText(rule.frequency, rule.interval), endText);
}

QString priorityStatusText(int priority)
{
    switch (CalendarUtils::normalizedPriority(priority)) {
    case 1:
        return MainWindow::tr("Priority: High");
    case 9:
        return MainWindow::tr("Priority: Low");
    default:
        return MainWindow::tr("Priority: Medium");
    }
}

QSet<QString> stringSetFromList(const QStringList &list)
{
    QSet<QString> set;
    for (const QString &value : list) {
        if (!value.isEmpty()) {
            set.insert(value);
        }
    }
    return set;
}

QList<int> alarmMinutesFromList(const QStringList &list, const QList<int> &fallback)
{
    QList<int> minutes;
    for (const QString &value : list) {
        bool ok = false;
        const int minute = value.toInt(&ok);
        if (ok && minute >= 0 && minute <= 60 && !minutes.contains(minute)) {
            minutes.append(minute);
        }
    }
    std::sort(minutes.begin(), minutes.end());
    return minutes.isEmpty() ? fallback : minutes;
}

QStringList alarmMinutesToList(const QList<int> &minutes)
{
    QStringList values;
    for (int minute : minutes) {
        if (minute >= 0 && minute <= 60 && !values.contains(QString::number(minute))) {
            values.append(QString::number(minute));
        }
    }
    return values;
}

template<typename T, typename Callback>
void watchFuture(QObject *parent, QFuture<T> future, Callback callback)
{
    auto *watcher = new QFutureWatcher<T>(parent);
    QObject::connect(watcher, &QFutureWatcher<T>::finished, parent, [watcher, callback, guard = QPointer<QObject>(parent)]() mutable {
        if (!guard) {
            return;
        }
        const T result = watcher->result();
        watcher->deleteLater();
        callback(result);
    });
    watcher->setFuture(future);
}

bool appointmentSaveSucceeded(const AppointmentSaveResult &result)
{
    return result.isOk();
}

} // namespace

MainWindow::MainWindow(OrganizerApplicationContext &context, QWidget *parent) :
    QMainWindow(parent),
    m_applicationContext(context),
    m_collectionService(context.collectionService()),
    m_appointmentReader(context.appointmentReader()),
    m_appointmentService(context.appointmentService()),
    m_taskService(context.taskService()),
    m_contactService(context.contactService()),
    m_calendarController(std::make_unique<CalendarController>(m_collectionService, m_appointmentReader, m_appointmentService)),
    m_taskController(std::make_unique<TaskController>(m_collectionService, m_taskService)),
    m_contactController(std::make_unique<ContactController>(m_collectionService, m_contactService)),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    //set layout first
    QMainWindow::centralWidget()->layout()->setContentsMargins(0, 0, 0, 0);
    ui->sidePanelLayout->setContentsMargins(0, 0, 0, 0);
    ui->sidePanelLayout->setSpacing(0);
    QWidget *mainPane = new QWidget;
    QVBoxLayout *mainPaneLayout = new QVBoxLayout(mainPane);
    mainPaneLayout->setContentsMargins(0, 0, 0, 0);
    mainPaneLayout->setSpacing(0);
    ui->gridLayout->removeWidget(ui->widgetAppointmentFindBar);
    ui->gridLayout_3->removeWidget(ui->widgetContactFindBar);
    ui->widgetContactFindBar->hide();
    const int tabWidgetIndex = ui->splitter->indexOf(ui->tabWidget);
    ui->splitter->insertWidget(tabWidgetIndex, mainPane);
    ui->tabWidget->setParent(mainPane);
    mainPaneLayout->addWidget(ui->tabWidget);
    ui->widgetAppointmentFindBar->setParent(mainPane);
    mainPaneLayout->addWidget(ui->widgetAppointmentFindBar);
    ui->widgetAppointmentFindBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->sidePanel->show();
    ui->splitter->setStretchFactor(1, 1);
    setupSidePanel();
    ui->mainToolBar->setFloatable(false);
    ui->mainToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    ui->tabWidget->setDocumentMode(true);
    ui->actionSide_Panel->setAutoRepeat(false);
    ui->actionSide_Panel->setCheckable(true);
    ui->actionSide_Panel->setChecked(true);
    connect(ui->splitter, &QSplitter::splitterMoved, this, [this]() {
        saveSettings();
    });
    connect(ui->calendarSplitter, &QSplitter::splitterMoved, this, [this]() {
        saveSettings();
    });
    connect(ui->tabWidget, &QTabWidget::currentChanged, this, [this]() {
        updateSidePanelContent();
        updateViewToggleAction();
        updateFindBarVisibility();
        ui->labelAppointmentFindStatus->clear();
        updateStatusItemCount();
        updateClipboardActionState();
    });
    //Setup database
    if (!m_applicationContext.reloadCollections()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not initialize calendar and contact storage."));
    }

    setWindowTitle(tr("LXQt Organizer"));

    //Setup empty lists
    appointmentList = QList<AppointmentOccurrence>();
    taskList = QList<TaskSnapshot>();
    holidayList=QList<Holiday>();
    contactList = QList<ContactSnapshot>();
    //set up models
    taskListModel = new TaskListModel(this);
    taskListModel->setCollectionSummaryProvider([this](const QString &collectionId) {
        return collectionSummary(CollectionKind::Calendar, collectionId);
    });
    proxyModelTasks = new QSortFilterProxyModel(this);
    proxyModelTasks->setSourceModel(taskListModel);
    calendarReloadWatcher = new QFutureWatcher<CalendarReloadPayload>(this);
    connect(calendarReloadWatcher, &QFutureWatcher<CalendarReloadPayload>::finished, this, [guard = QPointer<MainWindow>(this)]() {
        if (!guard) {
            return;
        }
        const CalendarReloadPayload payload = guard->calendarReloadWatcher->result();
        if (payload.generation == guard->calendarReloadGeneration) {
            guard->applyCalendarReloadPayload(payload);
        }
        if (guard->calendarReloadPending) {
            guard->calendarReloadPending = false;
            guard->startCalendarReload();
        }
    });
    contactReloadWatcher = new QFutureWatcher<ContactReloadPayload>(this);
    connect(contactReloadWatcher, &QFutureWatcher<ContactReloadPayload>::finished, this, [guard = QPointer<MainWindow>(this)]() {
        if (!guard) {
            return;
        }
        const ContactReloadPayload payload = guard->contactReloadWatcher->result();
        if (payload.generation == guard->contactReloadGeneration) {
            guard->applyContactReloadPayload(payload);
        }
        if (guard->contactReloadPending) {
            guard->contactReloadPending = false;
            guard->startContactReload();
        }
    });
    collectionFileRefreshTimer = new QTimer(this);
    collectionFileRefreshTimer->setSingleShot(true);
    collectionFileRefreshTimer->setInterval(500);
    connect(collectionFileRefreshTimer, &QTimer::timeout, this, [this]() {
        refreshCalendarView();
        refreshContactsView();
    });
    connect(&m_applicationContext.vdirChangeMonitor(), &VdirChangeMonitor::pathsChanged, this, [this](const QSet<QString> &) {
        collectionFileRefreshTimer->start();
    });
    ui->dayTimeline->setCollectionSummaryProvider([this](const QString &collectionId) {
        return collectionSummary(CollectionKind::Calendar, collectionId);
    });
    contactModel = new ContactModel(this);
    contactModel->setCollectionSummaryProvider([this](const QString &collectionId) {
        return collectionSummary(CollectionKind::AddressBook, collectionId);
    });
    proxyModelContacts = new ProxyModelContacts(this);

    //default setting values (first run)
    playAudio=1;
    applicationFontSize=18;

    loadSettings();

    playAudio=currentPreferences.m_playAudio;
    applicationFontSize=currentPreferences.m_applicationFontSize;

    SetApplicationFontSize(applicationFontSize);

    midnightTimer = new QTimer(this);
    midnightTimer->setSingleShot(true);
    connect(midnightTimer, &QTimer::timeout, this, [this]() {
        autoAdvanceToTodayAtMidnight();
        scheduleMidnightAdvance();
    });

    setWindowIcon(QIcon::fromTheme(QStringLiteral("lxqt-organizer")));
    ui->actionClose_Window->setShortcut(QKeySequence::Close);
    ui->actionNew_Appointment->setIconText(tr("New"));
    ui->actionNew_Task->setIconText(tr("Task"));
    ui->actionPrint->setText(tr("Print..."));
    connect(ui->actionExport_PDF, &QAction::triggered, this, [this] {
        printCurrentView(PrintDialog::OutputMode::SavePdf);
    });
    connect(ui->actionPrint_Preview, &QAction::triggered, this, [this] {
        printCurrentView(PrintDialog::OutputMode::Preview);
    });
    ui->actionExit->setShortcut(QKeySequence::Quit);
    ui->actionNew_Appointment->setShortcut(QKeySequence::New);
    ui->actionNew_Task->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N));
    ui->actionNew_Contact->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    ui->actionPrint->setShortcut(QKeySequence::Print);
    ui->actionCut->setShortcut(QKeySequence::Cut);
    ui->actionCopy->setShortcut(QKeySequence::Copy);
    ui->actionPaste->setShortcut(QKeySequence::Paste);
    ui->actionDelete->setShortcut(QKeySequence::Delete);
    ui->actionFind->setShortcut(QKeySequence::Find);
    ui->actionFind_Next->setShortcut(QKeySequence::FindNext);
    ui->actionFind_Previous->setShortcut(QKeySequence::FindPrevious);
    connect(ui->actionFind_Next, &QAction::triggered, this, [this]() { findInCurrentTab(true); });
    connect(ui->actionFind_Previous, &QAction::triggered, this, [this]() { findInCurrentTab(false); });
    ui->actionRefresh->setShortcut(QKeySequence::Refresh);
    ui->actionToday->setIconText(tr("Today"));
    ui->actionToday->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
    ui->actionPrevious_Month->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
    ui->actionNext_Month->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
    ui->actionPreferences->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    ui->actionSide_Panel->setShortcut(QKeySequence(Qt::Key_F9));
    ui->actionIncrease_Font->setShortcuts(QKeySequence::ZoomIn);
    ui->actionDecrease_Font->setShortcuts(QKeySequence::ZoomOut);
    ui->actionReset_Font->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    ui->actionQuick_Full_View->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
    ui->actionQuick_Full_View->setCheckable(true);
    if (QToolButton *todayButton = qobject_cast<QToolButton *>(ui->mainToolBar->widgetForAction(ui->actionToday))) {
        todayButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        todayButton->setText(ui->actionToday->iconText());
    }
    if (QToolButton *newButton = qobject_cast<QToolButton *>(ui->mainToolBar->widgetForAction(ui->actionNew_Appointment))) {
        newButton->setMenu(ui->menuNew);
        newButton->setPopupMode(QToolButton::MenuButtonPopup);
        newButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        newButton->setText(ui->actionNew_Appointment->iconText());
        newButton->setToolTip(tr("Create an appointment. Use the menu for tasks and contacts."));
    }
    if (QToolButton *quickFullButton = qobject_cast<QToolButton *>(ui->mainToolBar->widgetForAction(ui->actionQuick_Full_View))) {
        quickFullButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    }
    selectedDate = QDate::currentDate();
    scheduleMidnightAdvance();

    ui->statusBar->addWidget(ui->itemCountLabel, 1);
    selectedDateLabel = new QLabel(this);
    ui->statusBar->addPermanentWidget(selectedDateLabel);
    updateStatusSelectedDate();

    selectedMonth=selectedDate.month();
    selectedYear=selectedDate.year();

    //Set Contacts TableView
    ui->tableViewContacts->horizontalHeader()->setVisible(true);
    ui->tableViewContacts->horizontalHeader()->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    ui->tableViewContacts->horizontalHeader()->setStretchLastSection(false);
    ui->tableViewContacts->horizontalHeader()->setHighlightSections(false);
    ui->tableViewContacts->horizontalHeader()->setSectionsClickable(true);
    ui->tableViewContacts->horizontalHeader()->setSortIndicatorShown(true);
    ui->tableViewContacts->verticalHeader()->setVisible(false);
    ui->tableViewContacts->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 12);
    ui->tableViewContacts->setAlternatingRowColors(true);
    ui->tableViewContacts->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewContacts->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableViewContacts->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableViewContacts->setShowGrid(false);
    ui->tableViewContacts->setFrameShape(QFrame::NoFrame);
    ui->tableViewContacts->setSortingEnabled(true);
    ui->tableViewContacts->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->tableViewContacts, &QTableView::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = ui->tableViewContacts->indexAt(pos);
        if (index.isValid()) {
            ui->tableViewContacts->setCurrentIndex(index);
        }

        QMenu menu(this);
        QAction *newAction = menu.addAction(ui->actionNew_Contact->icon(), tr("New Contact"));
        menu.addSeparator();
        QAction *editAction = menu.addAction(tr("Edit Contact"));
        QAction *mailAction = menu.addAction(ui->actionMail_To->icon(), tr("Mail To..."));
        menu.addSeparator();
        QAction *deleteAction = menu.addAction(ui->actionDelete->icon(), tr("Delete Contact"));
        editAction->setEnabled(index.isValid());
        mailAction->setEnabled(index.isValid());
        deleteAction->setEnabled(index.isValid());

        QAction *selectedAction = menu.exec(ui->tableViewContacts->viewport()->mapToGlobal(pos));
        if (selectedAction == newAction) {
            NewContact();
        } else if (selectedAction == editAction && index.isValid()) {
            on_tableViewContacts_doubleClicked(index);
        } else if (selectedAction == mailAction && index.isValid()) {
            on_actionMail_To_triggered();
        } else if (selectedAction == deleteAction && index.isValid()) {
            on_actionDelete_triggered();
        }
    });
    updateViewToggleAction();

    //Setup widget Calendar
    ui->tableWidgetCalendar->setVerticalHeaderFormat(QCalendarWidget::ISOWeekNumbers);
    ui->tableWidgetCalendar->setHorizontalHeaderFormat(QCalendarWidget::ShortDayNames);
    ui->tableWidgetCalendar->setFirstDayOfWeek(locale.firstDayOfWeek());
    ui->tableWidgetCalendar->setGridVisible(false);
    ui->tableWidgetCalendar->setSelectedDate(selectedDate);
    ui->tableWidgetCalendar->setCurrentPage(selectedDate.year(), selectedDate.month());
    ui->tableWidgetCalendar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->calendarNavigationBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    QWidget *calendarTopBlock = new QWidget(ui->calendarListPane);
    calendarTopBlock->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    QVBoxLayout *calendarTopLayout = new QVBoxLayout(calendarTopBlock);
    calendarTopLayout->setContentsMargins(0, 0, 0, 0);
    calendarTopLayout->setSpacing(0);
    ui->verticalLayoutCalendarListPane->removeWidget(ui->tableWidgetCalendar);
    ui->verticalLayoutCalendarListPane->removeWidget(ui->calendarNavigationBar);
    calendarTopLayout->addWidget(ui->tableWidgetCalendar);
    calendarTopLayout->addWidget(ui->calendarNavigationBar);
    ui->verticalLayoutCalendarListPane->insertWidget(0, calendarTopBlock);
    ui->verticalLayoutCalendarListPane->setStretch(0, 0);
    ui->verticalLayoutCalendarListPane->setStretch(1, 1);
    ui->verticalLayoutCalendarListPane->setAlignment(calendarTopBlock, Qt::AlignTop);
    ui->calendarSplitter->setChildrenCollapsible(false);
    ui->calendarSplitter->setStretchFactor(0, 0);
    ui->calendarSplitter->setStretchFactor(1, 1);
    const int calendarButtonIconExtent = style()->pixelMetric(QStyle::PM_ButtonIconSize);
    const QSize calendarButtonIconSize(calendarButtonIconExtent, calendarButtonIconExtent);
    const int calendarButtonHeight = qMax(ui->pushButtonTodayCalendar->sizeHint().height(),
                                          calendarButtonIconExtent + 8);
    ui->pushButtonPreviousCalendar->setText(tr("Prev"));
    ui->pushButtonTodayCalendar->setText(tr("Today"));
    ui->pushButtonNextCalendar->setText(tr("Next"));
    ui->pushButtonPreviousCalendar->setIcon(QIcon::fromTheme(QStringLiteral("go-previous")));
    ui->pushButtonTodayCalendar->setIcon(QIcon());
    ui->pushButtonNextCalendar->setIcon(QIcon::fromTheme(QStringLiteral("go-next")));
    ui->pushButtonPreviousCalendar->setLayoutDirection(Qt::LeftToRight);
    ui->pushButtonTodayCalendar->setLayoutDirection(Qt::LeftToRight);
    ui->pushButtonNextCalendar->setLayoutDirection(Qt::RightToLeft);
    for (QToolButton *button : {ui->pushButtonPreviousCalendar, ui->pushButtonTodayCalendar, ui->pushButtonNextCalendar}) {
        button->setIconSize(calendarButtonIconSize);
        button->setMinimumHeight(calendarButtonHeight);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    }
    ui->pushButtonTodayCalendar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(ui->pushButtonPreviousCalendar, &QPushButton::clicked, this, &MainWindow::gotoPreviousMonth);
    connect(ui->pushButtonTodayCalendar, &QPushButton::clicked, this, &MainWindow::gotoToday);
    connect(ui->pushButtonNextCalendar, &QPushButton::clicked, this, &MainWindow::gotoNextMonth);
    connect(ui->tableWidgetCalendar, &QCalendarWidget::clicked, this, [this](const QDate &date) {
        setSelectedCalendarDate(date);
        refreshCalendarView();
    });
    connect(ui->tableWidgetCalendar, &QCalendarWidget::activated, this, [this](const QDate &date) {
        setSelectedCalendarDate(date);
        refreshCalendarView();
        NewAppointment();
    });
    connect(ui->tableWidgetCalendar, &MonthCalendarWidget::dateContextMenuRequested, this, [this](const QDate &date,
                                                                                                  const QPoint &globalPos) {
        setSelectedCalendarDate(date);
        refreshCalendarView();

        QMenu menu(this);
        QAction *newAppointmentAction = menu.addAction(ui->actionNew_Appointment->icon(), tr("New Appointment"));
        QAction *newTaskAction = menu.addAction(ui->actionNew_Task->icon(), tr("New Task"));

        QAction *selectedAction = menu.exec(globalPos);
        if (selectedAction == newAppointmentAction) {
            NewAppointment();
        } else if (selectedAction == newTaskAction) {
            NewTask();
        }
    });
    connect(ui->tableWidgetCalendar, &QCalendarWidget::currentPageChanged, this, [this](int year, int month) {
        if (selectedDate.year() != year || selectedDate.month() != month) {
            const int day = qMin(selectedDate.day(), QDate(year, month, 1).daysInMonth());
            setSelectedCalendarDate(QDate(year, month, day));
        } else {
            selectedMonth = month;
            selectedYear = year;
        }
        refreshCalendarView();
    });
    ui->dayTimeline->setLocale(locale);
    ui->dayTimeline->setDayViewTimeRange(currentPreferences.m_dayViewTimeStart,
                                         currentPreferences.m_dayViewTimeFinish);
    ui->dayTimeline->setDate(selectedDate);
    ui->dayTimeline->installEventFilter(this);
    ui->tableWidgetCalendar->installEventFilter(this);
    connect(ui->dayTimeline, &DayTimelineWidget::appointmentActivated, this, [this](const AppointmentOccurrence &appointment) {
        UpdateAppointment(appointment);
    });
    connect(ui->dayTimeline, &DayTimelineWidget::appointmentSelected, this, [this](const AppointmentOccurrence &) {
        ui->listViewDay->clearSelection();
        updateClipboardActionState();
        updateStatusItemCount();
    });
    connect(ui->dayTimeline, &DayTimelineWidget::appointmentTimeChangeRequested, this, [this](const AppointmentOccurrence &appointment,
                                                                                              const QTime &startTime,
                                                                                              const QTime &endTime) {
        RescheduleAppointment(appointment, startTime, endTime);
    });
    connect(ui->dayTimeline, &DayTimelineWidget::appointmentCreationRequested, this, [this](const QTime &startTime,
                                                                                            const QTime &endTime) {
        NewAppointment(startTime, endTime);
    });
    connect(ui->dayTimeline, &DayTimelineWidget::contextMenuRequested, this, [this](const AppointmentOccurrence &occurrence,
                                                                                    const QTime &startTime,
                                                                                    const QTime &endTime,
                                                                                    const QPoint &globalPos) {
        QMenu menu(this);
        QAction *newAction = menu.addAction(ui->actionNew_Appointment->icon(), tr("New Appointment"));
        QAction *pasteAction = menu.addAction(ui->actionPaste->icon(), tr("Paste Appointment"));
        pasteAction->setEnabled(CalendarSnapshot::hasAppointmentSnapshot(clipboardAppointment));
        menu.addSeparator();
        QAction *editAction = menu.addAction(tr("Edit Appointment"));
        const bool appointmentCompleted = CalendarSnapshot::appointmentDisplaySnapshot(occurrence).completed;
        QAction *completedAction = menu.addAction(appointmentCompleted ? tr("Mark as Not Done") : tr("Mark as Done"));
        menu.addSeparator();
        QAction *openUrlAction = menu.addAction(tr("Open URL"));
        QAction *openAttachmentAction = menu.addAction(QIcon::fromTheme(QStringLiteral("mail-attachment")), tr("Open Attachment"));
        menu.addSeparator();
        QAction *cutAction = menu.addAction(ui->actionCut->icon(), tr("Cut Appointment"));
        QAction *copyAction = menu.addAction(ui->actionCopy->icon(), tr("Copy Appointment"));
        menu.addSeparator();
        QAction *deleteAction = menu.addAction(ui->actionDelete->icon(), tr("Delete Appointment"));
        const bool hasAppointment = !occurrence.ref.storage.href.isEmpty();
        const QUrl appointmentUrl = hasAppointment ? openableUrlFromText(occurrenceUrl(occurrence).toString(), false) : QUrl();
        const QUrl attachmentUrl = hasAppointment ? openableUrlFromText(appointmentAttachmentUri(occurrence), true) : QUrl();
        const bool canChangeAppointment = hasAppointment
                && canEditStoredAppointment(occurrence)
                && m_collectionService.isCalendarWritable(occurrence.ref.storage.collectionId);
        editAction->setEnabled(hasAppointment);
        completedAction->setEnabled(canChangeAppointment);
        openUrlAction->setEnabled(appointmentUrl.isValid() && !appointmentUrl.isEmpty());
        openAttachmentAction->setEnabled(attachmentUrl.isValid() && !attachmentUrl.isEmpty());
        cutAction->setEnabled(canChangeAppointment);
        copyAction->setEnabled(hasAppointment);
        deleteAction->setEnabled(hasAppointment);

        QAction *selectedAction = menu.exec(globalPos);
        if (selectedAction == newAction) {
            NewAppointment(startTime, endTime);
        } else if (selectedAction == pasteAction) {
            pasteAppointmentFromClipboard(selectedDate, startTime);
        } else if (selectedAction == editAction && hasAppointment) {
            UpdateAppointment(occurrence);
        } else if (selectedAction == completedAction && canChangeAppointment) {
            setAppointmentCompleted(occurrence, !appointmentCompleted);
        } else if (selectedAction == openUrlAction && openUrlAction->isEnabled()) {
            if (!QDesktopServices::openUrl(appointmentUrl)) {
                QMessageBox::warning(this, tr("Organizer"), tr("Could not open the appointment URL."));
            }
        } else if (selectedAction == openAttachmentAction && openAttachmentAction->isEnabled()) {
            if (!QDesktopServices::openUrl(attachmentUrl)) {
                QMessageBox::warning(this, tr("Organizer"), tr("Could not open the appointment attachment."));
            }
        } else if (selectedAction == cutAction && canChangeAppointment) {
            copyAppointmentToClipboard(occurrence, true);
        } else if (selectedAction == copyAction && hasAppointment) {
            copyAppointmentToClipboard(occurrence, false);
        } else if (selectedAction == deleteAction && hasAppointment) {
            deleteAppointmentWithPrompt(occurrence);
        }
    });

    ui->listViewDay->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    ui->listViewDay->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->listViewDay->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->listViewDay->setAlternatingRowColors(false);
    ui->listViewDay->setTextElideMode(Qt::ElideRight);
    ui->listViewDay->setShowGrid(false);
    ui->listViewDay->setFrameShape(QFrame::NoFrame);
    ui->listViewDay->verticalHeader()->setVisible(false);
    ui->listViewDay->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 12);
    QHeaderView *agendaHeader = ui->listViewDay->horizontalHeader();
    agendaHeader->setVisible(false);
    agendaHeader->setHighlightSections(false);
    agendaHeader->setSectionsClickable(false);
    ui->listViewDay->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->listViewDay->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->listViewDay->setModel(proxyModelTasks);
    ui->listViewDay->installEventFilter(this);
    proxyModelTasks->setSortRole(Qt::UserRole);
    ui->listViewDay->setSortingEnabled(false);
    connect(ui->listViewDay->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &current) {
        if (current.isValid()) {
            ui->dayTimeline->clearSelection();
        }
        updateStatusItemCount();
    });
    connect(taskListModel, &TaskListModel::taskCompletionChanged, this, [this](int row, TaskSnapshot task) {
        watchFuture(this, m_taskController->updateTaskAsync(task), [this, row](const TaskService::TaskSaveResult &saveResult) {
            if (!saveResult.isOk()) {
                QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("task"), saveResult.status));
                refreshCalendarView();
                return;
            }
            taskListModel->replaceTaskSnapshot(row, saveResult.snapshot);
            QTimer::singleShot(0, this, [this]() {
                refreshCalendarView();
            });
        });
    });
    connect(taskListModel, &TaskListModel::taskTitleChanged, this, [this](int row, TaskSnapshot task) {
        watchFuture(this, m_taskController->updateTaskAsync(task), [this, row](const TaskService::TaskSaveResult &saveResult) {
            if (!saveResult.isOk()) {
                QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("task"), saveResult.status));
                refreshCalendarView();
                return;
            }
            taskListModel->replaceTaskSnapshot(row, saveResult.snapshot);
            QTimer::singleShot(0, this, [this]() {
                refreshCalendarView();
            });
        });
    });
    ui->listViewDay->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->listViewDay, &QTableView::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = ui->listViewDay->indexAt(pos);
        if (index.isValid()) {
            ui->listViewDay->setCurrentIndex(index);
            ui->dayTimeline->clearSelection();
            updateClipboardActionState();
        }

        QMenu menu(this);
        QAction *newAction = menu.addAction(ui->actionNew_Task->icon(), tr("New Task"));
        menu.addSeparator();
        QAction *editAction = menu.addAction(tr("Edit Task"));
        const bool taskCompleted = index.isValid() && index.siblingAtColumn(0).data(Qt::CheckStateRole).toInt() == Qt::Checked;
        QAction *completedAction = menu.addAction(taskCompleted ? tr("Mark as Not Completed") : tr("Mark as Completed"));
        menu.addSeparator();
        QAction *deleteAction = menu.addAction(ui->actionDelete->icon(), tr("Delete Task"));
        editAction->setEnabled(index.isValid());
        completedAction->setEnabled(index.isValid());
        deleteAction->setEnabled(index.isValid());

        QAction *selectedAction = menu.exec(ui->listViewDay->viewport()->mapToGlobal(pos));
        if (selectedAction == newAction) {
            NewTask();
        } else if (selectedAction == editAction && index.isValid()) {
            on_listViewDay_doubleClicked(index);
        } else if (selectedAction == completedAction && index.isValid()) {
            const QModelIndex sourceIndex = proxyModelTasks->mapToSource(index);
            taskListModel->setData(taskListModel->index(sourceIndex.row(), 0),
                                   taskCompleted ? Qt::Unchecked : Qt::Checked,
                                   Qt::CheckStateRole);
        } else if (selectedAction == deleteAction && index.isValid()) {
            deleteSelectedTaskWithPrompt();
        }
    });
    agendaHeader->setStretchLastSection(false);
    agendaHeader->setSectionResizeMode(QHeaderView::Fixed);
    agendaHeader->setSectionResizeMode(0, QHeaderView::Fixed);
    agendaHeader->setSectionResizeMode(1, QHeaderView::Stretch);
    agendaHeader->setSectionResizeMode(2, QHeaderView::Fixed);
    ui->listViewDay->setColumnWidth(0, 38);
    ui->listViewDay->setColumnWidth(2, 28);
    ui->appointmentsPane->setVisible(flagDayListVisible);
    ui->widgetAppointmentFindBar->hide();
    ui->toolButtonCloseAppointmentFind->setIcon(QIcon::fromTheme(QStringLiteral("window-close")));
    ui->lineEditAppointmentFind->setPlaceholderText(tr("Find"));
    ui->lineEditAppointmentFind->addAction(QIcon::fromTheme(QStringLiteral("edit-find")), QLineEdit::LeadingPosition);
    ui->lineEditQuickTask->addAction(QIcon::fromTheme(QStringLiteral("list-add")), QLineEdit::LeadingPosition);
    connect(ui->lineEditQuickTask, &QLineEdit::returnPressed, this, [this]() {
        const QString title = ui->lineEditQuickTask->text().trimmed();
        if (title.isEmpty()) {
            return;
        }
        QuickAddTask(title);
        ui->lineEditQuickTask->clear();
    });
    connect(ui->toolButtonCloseAppointmentFind, &QToolButton::clicked, this, &MainWindow::hideFindBar);
    QShortcut *closeAppointmentFindShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), ui->widgetAppointmentFindBar);
    closeAppointmentFindShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(closeAppointmentFindShortcut, &QShortcut::activated, this, &MainWindow::hideFindBar);
    connect(ui->toolButtonAppointmentFindNext, &QToolButton::clicked, this, [this]() { findInCurrentTab(true); });
    connect(ui->toolButtonAppointmentFindPrev, &QToolButton::clicked, this, [this]() { findInCurrentTab(false); });
    connect(ui->lineEditAppointmentFind, &QLineEdit::returnPressed, this, [this]() { findInCurrentTab(true); });
    connect(ui->lineEditAppointmentFind, &QLineEdit::textChanged, this, [this]() {
        ui->labelAppointmentFindStatus->clear();
    });
    updateViewToggleAction();


    ui->actionShow_Birthdays->setChecked(true);
    flagShowBirthdays=true;

    ui->actionShow_Holidays->setChecked(true);
    flagShowHolidays=true;

    refreshCollectionViews();
    if (sidePanelSplitterState.isEmpty() || !ui->splitter->restoreState(sidePanelSplitterState)) {
        const int panelWidth = qMin(qMax(160, width() / 5), qMax(160, width() / 2));
        ui->splitter->setSizes({panelWidth, qMax(100, width() - panelWidth)});
    }
    if (calendarSplitterState.isEmpty() || !ui->calendarSplitter->restoreState(calendarSplitterState)) {
        QTimer::singleShot(0, this, [this]() {
            const int availableWidth = ui->calendarSplitter->width();
            if (availableWidth <= 0) {
                return;
            }
            const int leftWidth = qMin(qMax(320, availableWidth / 3), 460);
            ui->calendarSplitter->setSizes({leftWidth, qMax(240, availableWidth - leftWidth)});
        });
    }


}

OrganizerApplicationContext &MainWindow::applicationContext()
{
    return m_applicationContext;
}

const CollectionService &MainWindow::collectionService() const
{
    return m_collectionService;
}

const AppointmentReader &MainWindow::appointmentReader() const
{
    return m_appointmentReader;
}

const AppointmentService &MainWindow::appointmentService() const
{
    return m_appointmentService;
}

const TaskService &MainWindow::taskService() const
{
    return m_taskService;
}

const ContactService &MainWindow::contactService() const
{
    return m_contactService;
}

MainWindow::~MainWindow()
{
    if (calendarReloadWatcher && calendarReloadWatcher->isRunning()) {
        calendarReloadWatcher->waitForFinished();
    }
    if (contactReloadWatcher && contactReloadWatcher->isRunning()) {
        contactReloadWatcher->waitForFinished();
    }
    delete ui;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == ui->dayTimeline
         || watched == ui->listViewDay
         || watched == ui->tableWidgetCalendar)
            && event->type() == QEvent::KeyPress
            && handleCalendarKeyPress(static_cast<QKeyEvent *>(event))) {
        return true;
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (auto *application = qobject_cast<LXQtOrganizerApplication *>(QApplication::instance())) {
        if (application->shouldHideWindowToTray(this)) {
            event->ignore();
            application->hideWindowToTray(this);
            return;
        }
    }

    QMainWindow::closeEvent(event);
}

void MainWindow::setupSidePanel()
{
    sidePanelModel = new QStandardItemModel(this);
    ui->treeViewSidePanel->setModel(sidePanelModel);
    ui->treeViewSidePanel->setIndentation(0);
    ui->treeViewSidePanel->setAllColumnsShowFocus(true);
    ui->treeViewSidePanel->setItemDelegate(new SidePanelDelegate(ui->treeViewSidePanel));

    connect(sidePanelModel, &QStandardItemModel::itemChanged, this, [this](QStandardItem *item) {
        if (!item
                || static_cast<SidePanel::ItemType>(item->data(SidePanel::TypeRole).toInt()) != SidePanel::ItemType::Collection) {
            return;
        }

        const bool contactsTab = ui->tabWidget->currentWidget() == ui->tabContacts;
        const QString collectionId = item->data(SidePanel::CollectionIdRole).toString();
        QSet<QString> &hiddenCollections = contactsTab ? hiddenContactCollectionIds : hiddenCalendarCollectionIds;
        if (item->checkState() == Qt::Checked) {
            hiddenCollections.remove(collectionId);
        } else {
            hiddenCollections.insert(collectionId);
        }

        if (contactsTab) {
            updateContactModel();
        }
        refreshCalendarView();
        saveSettings();
    });

    connect(ui->treeViewSidePanel, &QTreeView::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = ui->treeViewSidePanel->indexAt(pos);
        if (!index.isValid()
                || static_cast<SidePanel::ItemType>(index.data(SidePanel::TypeRole).toInt()) != SidePanel::ItemType::Collection) {
            return;
        }

        const bool contactsTab = ui->tabWidget->currentWidget() == ui->tabContacts;
        const CollectionKind kind = contactsTab ? CollectionKind::AddressBook : CollectionKind::Calendar;
        Collection collection;
        if (!collectionForId(kind, index.data(SidePanel::CollectionIdRole).toString(), &collection) || !collection.discovered) {
            return;
        }

        QMenu menu(ui->treeViewSidePanel);
        QAction *editAction = menu.addAction(QIcon::fromTheme(QStringLiteral("document-properties")), tr("Edit Collection Metadata..."));
        editAction->setEnabled(m_collectionService.isMetadataWritable(kind, collection.id));
        if (menu.exec(ui->treeViewSidePanel->viewport()->mapToGlobal(pos)) == editAction && editAction->isEnabled()) {
            editDiscoveredCollectionMetadata(kind, collection.id);
        }
    });

    connect(ui->treeViewSidePanel, &QTreeView::clicked, this, [this](const QModelIndex &index) {
        if (!index.isValid()) {
            return;
        }

        selectedSidePanelKey = index.data(SidePanel::KeyRole).toString();
        if (static_cast<SidePanel::ItemType>(index.data(SidePanel::TypeRole).toInt()) == SidePanel::ItemType::Source) {
            ui->treeViewSidePanel->setExpanded(index, !ui->treeViewSidePanel->isExpanded(index));
            ui->treeViewSidePanel->viewport()->update();
        }
    });

    connect(ui->treeViewSidePanel->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &current) {
        if (current.isValid()) {
            selectedSidePanelKey = current.data(SidePanel::KeyRole).toString();
        }
    });
}

void MainWindow::setSidePanelVisible(bool visible)
{
    ui->actionSide_Panel->setChecked(visible);

    if (!visible) {
        ui->sidePanel->hide();
        saveSettings();
        return;
    }

    updateSidePanelContent();
    ui->sidePanel->show();
    ui->treeViewSidePanel->setFocus();
    ui->actionSide_Panel->setChecked(true);

    const QList<int> sizes = ui->splitter->sizes();
    if (sizes.isEmpty() || sizes.constFirst() <= 0) {
        const int panelLimit = qMax(16, width() / 2);
        const int preferredWidth = qMin(width() / 5,
                                        40 * ui->sidePanel->fontMetrics().horizontalAdvance(QLatin1Char(' ')));
        const int panelWidth = qMin(panelLimit, qMax(16, preferredWidth));
        ui->splitter->setSizes({panelWidth, qMax(100, width() - panelWidth)});
    }
    saveSettings();
}

void MainWindow::updateSidePanelContent()
{
    if (!sidePanelModel) {
        return;
    }

    const bool contactsTab = ui->tabWidget->currentWidget() == ui->tabContacts;
    const QString kindKey = contactsTab ? QStringLiteral("contacts") : QStringLiteral("calendars");
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    const QList<CollectionSource> sources = contactsTab ? catalog->addressBookSources() : catalog->calendarSources();
    const QList<Collection> collections = contactsTab ? catalog->addressBookList() : catalog->calendarList();
    const QString selectedKey = selectedSidePanelKey;

    {
        const QSignalBlocker blocker(sidePanelModel);
        sidePanelModel->clear();

        for (const CollectionSource &source : sources) {
            const QList<Collection> sourceCollections = collectionsForSource(source, collections);
            if (sourceCollections.isEmpty()) {
                continue;
            }

            QStandardItem *sourceItem = new QStandardItem(collectionSourceTitle(source));
            QFont sourceFont = sourceItem->font();
            sourceFont.setBold(true);
            sourceItem->setFont(sourceFont);
            const QString headerKey = kindKey + QStringLiteral(":source:") + source.id;
            sourceItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            sourceItem->setData(static_cast<int>(SidePanel::ItemType::Source), SidePanel::TypeRole);
            sourceItem->setData(headerKey, SidePanel::KeyRole);

            for (const Collection &collection : sourceCollections) {
                const bool collectionVisible = contactsTab
                        ? isContactCollectionVisible(collection.id)
                        : isCalendarCollectionVisible(collection.id);
                const QString rowKey = kindKey + QStringLiteral(":collection:") + collection.id;

                QStandardItem *collectionItem = new QStandardItem(collection.displayName);
                collectionItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
                collectionItem->setCheckState(collectionVisible ? Qt::Checked : Qt::Unchecked);
                collectionItem->setToolTip(collection.canonicalPath);
                collectionItem->setData(static_cast<int>(SidePanel::ItemType::Collection), SidePanel::TypeRole);
                collectionItem->setData(rowKey, SidePanel::KeyRole);
                collectionItem->setData(collection.id, SidePanel::CollectionIdRole);
                collectionItem->setData(QColor(collection.color), SidePanel::ColorRole);
                sourceItem->appendRow(collectionItem);
            }
            sidePanelModel->appendRow(sourceItem);
        }
    }

    ui->treeViewSidePanel->expandAll();

    if (!selectedKey.isEmpty()) {
        const QModelIndexList matches = sidePanelModel->match(sidePanelModel->index(0, 0),
                                                              SidePanel::KeyRole,
                                                              selectedKey,
                                                              1,
                                                              Qt::MatchExactly | Qt::MatchRecursive);
        if (!matches.isEmpty()) {
            if (QItemSelectionModel *selectionModel = ui->treeViewSidePanel->selectionModel()) {
                selectionModel->setCurrentIndex(matches.constFirst(),
                                                QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            }
        }
    }
}

void MainWindow::NewAppointment(const QTime &initialStartTime, const QTime &initialEndTime, bool startRepeating)
{
    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::Calendar);
    if (collectionSelection.options.isEmpty()) {
        QMessageBox::warning(this, tr("Organizer"), tr("No writable calendar collection is available."));
        return;
    }

    DialogAppointment::State dialogState;
    dialogState.data = m_calendarController->defaultAppointmentEditorData(selectedDate, locale);
    dialogState.data.earlyWarningDays = currentPreferences.m_defaultEarlyWarningDays;
    dialogState.data.alarmMinutes = currentPreferences.m_defaultAlarmMinutes;
    dialogState.collectionOptions = collectionSelection.options;
    dialogState.currentCollectionIndex = collectionSelection.currentIndex;
    dialogState.locale = locale;
    if (initialStartTime.isValid() && initialEndTime.isValid() && initialStartTime < initialEndTime) {
        dialogState.data.startTime = initialStartTime;
        dialogState.data.endTime = initialEndTime;
    }
    dialogState.data.recurrenceRule.repeats = startRepeating;

    DialogAppointment appointmentDialog(this, dialogState);
    appointmentDialog.setModal(true);
    if (appointmentDialog.exec() == QDialog::Accepted ) {
        const EventFields appointmentData = appointmentDialog.data();
        setSelectedCalendarDate(appointmentData.date);

        watchFuture(this, m_calendarController->addAppointmentAsync(appointmentData), [this](StorageStatus status) {
            if (!operationSucceeded(status)) {
                QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("appointment"), status));
                return;
            }
            refreshCalendarView();
        });
    }
}

void MainWindow::QuickAddTask(const QString &title)
{
    const QString trimmedTitle = title.trimmed();
    if (trimmedTitle.isEmpty()) {
        return;
    }

    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::Calendar);
    if (collectionSelection.options.isEmpty()) {
        QMessageBox::warning(this, tr("Organizer"), tr("No writable calendar collection is available."));
        return;
    }

    TaskFields taskData;
    taskData.title = trimmedTitle;
    taskData.earlyWarningDays = currentPreferences.m_defaultEarlyWarningDays;
    TaskSnapshot task;
    task.todo = CalendarSnapshot::todoSnapshot(CalendarEditorMapper::createTodo(taskData));

    watchFuture(this,
                m_taskController->addTaskAsync(task, collectionSelection.options.at(collectionSelection.currentIndex).second),
                [this](const TaskService::TaskSaveResult &saveResult) {
        if (!saveResult.isOk()) {
            QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("task"), saveResult.status));
            refreshCalendarView();
            return;
        }
        refreshCalendarView();
    });
}

void MainWindow::NewTask()
{
    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::Calendar);
    if (collectionSelection.options.isEmpty()) {
        QMessageBox::warning(this, tr("Organizer"), tr("No writable calendar collection is available."));
        return;
    }

    TaskFields taskData;
    taskData.earlyWarningDays = currentPreferences.m_defaultEarlyWarningDays;
    TaskSnapshot task;
    task.todo = CalendarSnapshot::todoSnapshot(CalendarEditorMapper::createTodo(taskData));
    QString collectionId;
    if (!editTaskInDialog(&task,
                          tr("New Task"),
                          collectionSelection.options,
                          collectionSelection.currentIndex,
                          &collectionId)) {
        return;
    }

    watchFuture(this, m_taskController->addTaskAsync(task, collectionId), [this](const TaskService::TaskSaveResult &saveResult) {
        if (!saveResult.isOk()) {
            QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("task"), saveResult.status));
            refreshCalendarView();
            return;
        }
        refreshCalendarView();
    });
}

void MainWindow::EditTask(const TaskSnapshot &task)
{
    if (!task.storage.isValid() || task.todo.isNull()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load task."));
        refreshCalendarView();
        return;
    }
    if (!m_collectionService.isCalendarWritable(task.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This task belongs to a read-only or unavailable collection."));
        refreshCalendarView();
        return;
    }

    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::Calendar,
                                                                               task.storage.collectionId);

    TaskSnapshot editedTask = CalendarSnapshot::cloneTaskSnapshot(task);
    QString collectionId = task.storage.collectionId;
    if (!editTaskInDialog(&editedTask,
                          tr("Edit Task"),
                          collectionSelection.options,
                          collectionSelection.currentIndex,
                          &collectionId)) {
        return;
    }

    if (!collectionId.isEmpty() && collectionId != editedTask.storage.collectionId
            && !m_collectionService.isCalendarWritable(collectionId)) {
        warnReadOnlyCollection(CollectionKind::Calendar);
        refreshCalendarView();
        return;
    }

    const bool moving = !collectionId.isEmpty() && collectionId != editedTask.storage.collectionId;
    if (moving) {
        watchFuture(this, m_taskController->moveTaskAsync(editedTask, collectionId), [this](const TaskService::TaskMoveResult &moveResult) {
            if (!moveResult.succeededAndCleanedUp()) {
                QMessageBox::warning(this, tr("Organizer"), moveFailureMessage(tr("task"), moveResult.move));
                refreshCalendarView();
                return;
            }
            refreshCalendarView();
        });
        return;
    }
    watchFuture(this, m_taskController->updateTaskAsync(editedTask), [this](const TaskService::TaskSaveResult &updateResult) {
        if (!updateResult.isOk()) {
            QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("task"), updateResult.status));
            refreshCalendarView();
            return;
        }
        refreshCalendarView();
    });
}

void MainWindow::UpdateAppointment(const AppointmentOccurrence &selectedAppointment)
{
    AppointmentOccurrence currentAppointment = selectedAppointment;
    if (currentAppointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(currentAppointment)) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load appointment."));
        refreshCalendarView();
        return;
    }
    if (!m_collectionService.isCalendarWritable(currentAppointment.ref.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This appointment belongs to a read-only or unavailable collection."));
        refreshCalendarView();
        return;
    }
    const bool recurrenceOccurrence = isRecurringAppointmentOccurrence(currentAppointment);
    const bool rangeException = isThisAndFutureException(currentAppointment);
    const bool rangeAnchor = rangeException && isThisAndFutureAnchorOccurrence(currentAppointment);
    const bool rangeCoveredOccurrence = rangeException && !rangeAnchor;
    bool editSeries = false;
    if (recurrenceOccurrence) {
        QMessageBox scopeBox(this);
        scopeBox.setWindowTitle(tr("Organizer"));
        const QString scopeMessage = rangeCoveredOccurrence
                ? tr("This occurrence is part of a this-and-future change. Edit the entire series?")
                : rangeException
                  ? tr("Edit this and future occurrences or the entire series?")
                  : tr("Edit this occurrence or the entire series?");
        scopeBox.setText(scopeMessage);
        QPushButton *occurrenceButton = rangeCoveredOccurrence
                ? nullptr
                : scopeBox.addButton(rangeException
                                     ? tr("This And Future")
                                     : tr("This Occurrence"),
                                     QMessageBox::AcceptRole);
        QPushButton *seriesButton = scopeBox.addButton(tr("Entire Series"), QMessageBox::ActionRole);
        scopeBox.addButton(QMessageBox::Cancel);
        scopeBox.exec();
        QAbstractButton *clickedButton = scopeBox.clickedButton();
        if (clickedButton == seriesButton) {
            editSeries = true;
        } else if (rangeCoveredOccurrence || clickedButton != occurrenceButton) {
            refreshCalendarView();
            return;
        }
    }

    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::Calendar,
                                                                               currentAppointment.ref.storage.collectionId);

    DialogAppointment::State dialogState;
    AppointmentOccurrence dialogAppointment = currentAppointment;
    if (editSeries) {
        dialogAppointment = m_appointmentReader.appointmentSeriesSnapshot(currentAppointment.ref);
        if (dialogAppointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(dialogAppointment)) {
            QMessageBox::warning(this, tr("Organizer"), tr("Could not load appointment series."));
            refreshCalendarView();
            return;
        }
    }
    dialogState.data = m_calendarController->editorDataForOccurrence(dialogAppointment, locale);
    if (recurrenceOccurrence && !editSeries) {
        dialogState.data.recurrenceRule.repeats = false;
    }
    dialogState.collectionOptions = collectionSelection.options;
    dialogState.currentCollectionIndex = collectionSelection.currentIndex;
    dialogState.locale = locale;
    dialogState.mode = DialogAppointment::Mode::Edit;
    dialogState.allowCollectionChange = !recurrenceOccurrence;
    dialogState.allowRecurrenceEdit = !recurrenceOccurrence;
    dialogState.allowTimeZoneEdit = !recurrenceOccurrence;

    DialogAppointment appointmentDialog(this, dialogState);
    appointmentDialog.setModal(true);
    if (appointmentDialog.exec() == QDialog::Accepted ) {
        const EventFields appointmentData = appointmentDialog.data();
        setSelectedCalendarDate(appointmentData.date);
        const QString destinationCollectionId = appointmentData.collectionId.isEmpty()
                ? currentAppointment.ref.storage.collectionId
                : appointmentData.collectionId;
        if (recurrenceOccurrence) {
            if (destinationCollectionId != currentAppointment.ref.storage.collectionId) {
                QMessageBox::warning(this, tr("Organizer"), tr("Individual recurrence occurrences cannot be moved to another collection."));
                refreshCalendarView();
                return;
            }
            auto future = editSeries
                    ? m_calendarController->updateAppointmentSeriesAsync(currentAppointment, appointmentData)
                    : m_calendarController->updateAppointmentOccurrenceAsync(currentAppointment, appointmentData);
            watchFuture(this, future, [this, editSeries](StorageStatus saveStatus) {
                if (!operationSucceeded(saveStatus)) {
                    QMessageBox::warning(this, tr("Organizer"),
                                         editSeries
                                         ? operationFailureMessage(tr("save"), tr("appointment series"), saveStatus)
                                         : operationFailureMessage(tr("save"), tr("appointment occurrence"), saveStatus));
                    refreshCalendarView();
                    return;
                }
                refreshCalendarView();
            });
            return;
        }

        const bool moving = destinationCollectionId != currentAppointment.ref.storage.collectionId;
        if (moving && !m_collectionService.isCalendarWritable(destinationCollectionId)) {
            warnReadOnlyCollection(CollectionKind::Calendar);
            refreshCalendarView();
            return;
        }

        watchFuture(this,
                    m_calendarController->saveAppointmentAsync(currentAppointment, appointmentData, destinationCollectionId),
                    [this](const AppointmentSaveResult &saveResult) {
            if (!appointmentSaveSucceeded(saveResult)) {
                QMessageBox::warning(this, tr("Organizer"), appointmentSaveFailureMessage(tr("appointment"), saveResult));
                refreshCalendarView();
                return;
            }
            refreshCalendarView();
        });
    }

}

void MainWindow::RescheduleAppointment(const AppointmentOccurrence &currentAppointment, const QTime &startTime, const QTime &endTime)
{
    if (currentAppointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(currentAppointment)) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load appointment."));
        refreshCalendarView();
        return;
    }
    if (!startTime.isValid() || !endTime.isValid() || startTime >= endTime) {
        refreshCalendarView();
        return;
    }
    const bool recurrenceOccurrence = isRecurringAppointmentOccurrence(currentAppointment);
    if (!canEditStoredAppointment(currentAppointment) && !recurrenceOccurrence) {
        QMessageBox::information(this,
                                 tr("Organizer"),
                                 tr("Recurring appointments are read-only. Edit the calendar file in the application that created the recurrence."));
        refreshCalendarView();
        return;
    }
    if (!m_collectionService.isCalendarWritable(currentAppointment.ref.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This appointment belongs to a read-only or unavailable collection."));
        refreshCalendarView();
        return;
    }

    if (recurrenceOccurrence) {
        if (isThisAndFutureException(currentAppointment)) {
            QMessageBox::information(this,
                                     tr("Organizer"),
                                     tr("This appointment changes this and future occurrences. Open the editor to change it."));
            refreshCalendarView();
            return;
        }
        EventFields appointmentData = m_calendarController->editorDataForOccurrence(currentAppointment, locale);
        appointmentData.startTime = startTime;
        appointmentData.endTime = endTime;
        appointmentData.recurrenceRule.repeats = false;
        watchFuture(this,
                    m_calendarController->updateAppointmentOccurrenceAsync(currentAppointment, appointmentData),
                    [this](StorageStatus status) {
            if (!operationSucceeded(status)) {
                QMessageBox::warning(this, tr("Organizer"),
                                     operationFailureMessage(tr("save"), tr("appointment occurrence"), status));
            }
            refreshCalendarView();
        });
        return;
    }

    EventFields appointmentData = m_calendarController->editorDataForOccurrence(currentAppointment, locale);
    appointmentData.date = currentAppointment.start.date();
    appointmentData.startTime = startTime;
    appointmentData.endTime = endTime;
    watchFuture(this,
                m_calendarController->saveAppointmentAsync(currentAppointment,
                                                          appointmentData,
                                                          currentAppointment.ref.storage.collectionId),
                [this](const AppointmentSaveResult &saveResult) {
        if (!appointmentSaveSucceeded(saveResult)) {
            QMessageBox::warning(this, tr("Organizer"), appointmentSaveFailureMessage(tr("appointment"), saveResult));
        }
        refreshCalendarView();
    });
}

void MainWindow::loadAppointments()
{
    const QDate visibleStart = firstDateOfMonth(selectedYear, selectedMonth);
    const QDate visibleEnd = lastDateOfMonth(selectedYear, selectedMonth);
    const CalendarReloadPayload payload = loadCalendarReloadPayload(visibleStart, visibleEnd, QDate::currentDate());
    appointmentList = payload.appointmentList;
    showReadFailuresStatus(payload.readFailures);
}

MainWindow::CalendarReloadPayload MainWindow::loadCalendarReloadPayload(const QDate &visibleStart,
                                                                        const QDate &visibleEnd,
                                                                        const QDate &today) const
{
    CalendarReloadPayload payload;
    if (visibleStart.isValid() && visibleEnd.isValid()) {
        QList<ReadFailure> rangeReadFailures;
        appendUniqueAppointmentOccurrences(
                payload.appointmentList,
                m_appointmentReader.appointmentOccurrencesInDateRange(visibleStart, visibleEnd, &rangeReadFailures));
        appendUniqueReadFailures(payload.readFailures, rangeReadFailures);
    }

    QList<ReadFailure> todayReadFailures;
    appendUniqueAppointmentOccurrences(
            payload.appointmentList,
            m_appointmentReader.appointmentOccurrencesInDateRange(today, today.addDays(1), &todayReadFailures));
    appendUniqueReadFailures(payload.readFailures, todayReadFailures);

    QList<ReadFailure> taskReadFailures;
    payload.taskList = m_taskController->taskSnapshots(&taskReadFailures);
    appendUniqueReadFailures(payload.readFailures, taskReadFailures);
    return payload;
}

void MainWindow::loadTasks()
{
    QList<ReadFailure> readFailures;
    taskList = m_taskController->taskSnapshots(&readFailures);
    showReadFailuresStatus(readFailures);
    rollForwardTasks();
}

void MainWindow::rollForwardTasks()
{
    const QDate today = QDate::currentDate();
    for (TaskSnapshot &snapshot : taskList) {
        TaskSnapshot updatedTask = snapshot;
        if (!TaskController::rollForwardTaskTo(&updatedTask, today)
                || !m_collectionService.isCalendarWritable(snapshot.storage.collectionId)) {
            continue;
        }
        watchFuture(this, m_taskController->updateTaskAsync(updatedTask), [this](const TaskService::TaskSaveResult &saveResult) {
            if (saveResult.isOk()) {
                refreshCalendarView();
            }
        });
    }
}

void MainWindow::reloadCalendarData()
{
    setSelectedCalendarDate(selectedDate);

    AddHolidaysToHolidayList(selectedYear);
    startCalendarReload();
}

void MainWindow::refreshCalendarView()
{
    reloadCalendarData();
    renderMonthView();
    updateTaskModel();
    updateStatusSelectedDate();
    Q_EMIT reminderDataChanged();
}

void MainWindow::startCalendarReload()
{
    ++calendarReloadGeneration;
    if (calendarReloadWatcher->isRunning()) {
        calendarReloadPending = true;
        return;
    }

    const int generation = calendarReloadGeneration;
    const QDate visibleStart = firstDateOfMonth(selectedYear, selectedMonth);
    const QDate visibleEnd = lastDateOfMonth(selectedYear, selectedMonth);
    const QDate today = QDate::currentDate();
    calendarReloadWatcher->setFuture(QtConcurrent::run([this, generation, visibleStart, visibleEnd, today]() {
        CalendarReloadPayload payload = loadCalendarReloadPayload(visibleStart, visibleEnd, today);
        payload.generation = generation;
        return payload;
    }));
}

void MainWindow::applyCalendarReloadPayload(const CalendarReloadPayload &payload)
{
    appointmentList = payload.appointmentList;
    taskList = payload.taskList;
    showReadFailuresStatus(payload.readFailures);
    rollForwardTasks();
    renderMonthView();
    updateTaskModel();
    updateStatusSelectedDate();
}

void MainWindow::refreshContactsView()
{
    startContactReload();
}

MainWindow::ContactReloadPayload MainWindow::loadContactReloadPayload() const
{
    ContactReloadPayload payload;
    payload.contactList = m_contactController->contactSnapshots(&payload.readFailures);
    return payload;
}

void MainWindow::startContactReload()
{
    ++contactReloadGeneration;
    if (contactReloadWatcher->isRunning()) {
        contactReloadPending = true;
        return;
    }

    const int generation = contactReloadGeneration;
    contactReloadWatcher->setFuture(QtConcurrent::run([this, generation]() {
        ContactReloadPayload payload = loadContactReloadPayload();
        payload.generation = generation;
        return payload;
    }));
}

void MainWindow::applyContactReloadPayload(const ContactReloadPayload &payload)
{
    contactList = payload.contactList;
    showReadFailuresStatus(payload.readFailures);
    updateContactDependentViews();
}

void MainWindow::updateContactDependentViews()
{
    updateContactModel();
    renderMonthView();
}

void MainWindow::refreshCollectionViews()
{
    refreshContactsView();
    refreshCalendarView();
    updateCollectionActionState();
    updateSidePanelContent();
}

void MainWindow::scheduleMidnightAdvance()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime nextMidnight(QDate::currentDate().addDays(1), QTime(0, 0), QTimeZone::systemTimeZone());
    const qint64 msecsUntilMidnight = qMax<qint64>(1000, now.msecsTo(nextMidnight));
    midnightTimer->start(static_cast<int>(msecsUntilMidnight));
}

void MainWindow::autoAdvanceToTodayAtMidnight()
{
    const QDate today = QDate::currentDate();
    if (selectedDate == today.addDays(-1)) {
        setSelectedCalendarDate(today);
    }

    refreshCalendarView();
}

void MainWindow::updateTaskModel()
{
    taskListModel->setTaskSnapshots(getVisibleTaskSnapshots());
    ui->dayTimeline->setAppointments(getSortedDayList(selectedDate));
    updateStatusItemCount();
}

QList<AppointmentOccurrence> MainWindow::getSortedDayList(QDate theDate)
{
    QList<AppointmentOccurrence> dayList = QList<AppointmentOccurrence>();
        for (const AppointmentOccurrence &occurrence : appointmentList)
        {
            if (!isCalendarCollectionVisible(occurrence.ref.storage.collectionId)) {
                continue;
            }
            if (AppointmentOccurrences::overlapsDate(occurrence, theDate))
            {
                dayList.append(occurrence);
            }
        }
        std::sort(dayList.begin(), dayList.end(), [](const AppointmentOccurrence &first, const AppointmentOccurrence &second) {
            return appointmentStartsBefore(first, second);
        });

        return dayList;

}

QList<TaskSnapshot> MainWindow::getVisibleTaskSnapshots() const
{
    QList<TaskSnapshot> visibleTasks;
    for (const TaskSnapshot &task : taskList) {
        if (isCalendarCollectionVisible(task.storage.collectionId)) {
            visibleTasks.append(task);
        }
    }
    return visibleTasks;
}

void MainWindow::renderMonthView()
{
    selectedMonth = selectedDate.month();
    selectedYear = selectedDate.year();

    QHash<QDate, MonthCalendarWidget::DateIndicator> indicators;
    auto addIndicator = [&indicators](const QDate &date, bool holidayStyle = false) {
        if (date.isValid()) {
            MonthCalendarWidget::DateIndicator indicator = indicators.value(date);
            if (holidayStyle) {
                ++indicator.holidayCount;
            } else {
                ++indicator.normalCount;
            }
            indicators[date] = indicator;
        }
    };
    auto shouldHighlight = [](CalendarUtils::HighlightMode mode, const QDate &date) {
        switch (mode) {
        case CalendarUtils::HighlightMode::Never:
            return false;
        case CalendarUtils::HighlightMode::Future:
            return date >= QDate::currentDate();
        case CalendarUtils::HighlightMode::Holiday:
        case CalendarUtils::HighlightMode::Always:
        default:
            return true;
        }
    };

    if (flagShowHolidays) {
        for (const Holiday &holiday : holidayList) {
            const QDate date = QDate::fromString(holiday.m_date);
            if (date.year() == selectedYear && date.month() == selectedMonth) {
                addIndicator(date, true);
            }
        }
    }

    if (flagShowBirthdays) {
        for (const ContactSnapshot &contact : contactList) {
            if (!isContactCollectionVisible(contact.storage.collectionId)) {
                continue;
            }
            const QDate birth = contact.addressee().birthday().date();
            if (birth.isValid() && ContactUtils::addToCalendar(contact.addressee()) == 1) {
                addIndicator(QDate(selectedYear, birth.month(), birth.day()));
            }
        }
    }

    for (const AppointmentOccurrence &appointment : appointmentList) {
        if (!isCalendarCollectionVisible(appointment.ref.storage.collectionId)) {
            continue;
        }
        const QDate monthStart = firstDateOfMonth(selectedYear, selectedMonth);
        const QDate monthEnd = lastDateOfMonth(selectedYear, selectedMonth);
        const QDate appointmentStart = appointment.start.date();
        const QDate displayEndDate = AppointmentOccurrences::displayEndDate(appointment);
        const QDate appointmentEnd = displayEndDate.isValid()
                ? displayEndDate
                : appointmentStart;
        const CalendarUtils::HighlightMode mode =
                CalendarSnapshot::appointmentDisplaySnapshot(appointment).highlightMode;
        if (appointmentStart.isValid() && monthStart.isValid() && monthEnd.isValid()
                && appointmentStart <= monthEnd && appointmentEnd >= monthStart) {
            const QDate firstMarkedDate = appointmentStart < monthStart ? monthStart : appointmentStart;
            const QDate lastMarkedDate = appointmentEnd > monthEnd ? monthEnd : appointmentEnd;
            for (QDate date = firstMarkedDate; date <= lastMarkedDate; date = date.addDays(1)) {
                if (shouldHighlight(mode, date)) {
                    addIndicator(date, mode == CalendarUtils::HighlightMode::Holiday);
                }
            }
        }
    }

    for (const TaskSnapshot &task : taskList) {
        if (!isCalendarCollectionVisible(task.storage.collectionId) || task.todo.isNull() || !task.todo->hasDueDate()) {
            continue;
        }

        const CalendarUtils::HighlightMode mode = CalendarSnapshot::taskDisplaySnapshot(task).highlightMode;
        if (task.todo->recurs()) {
            const QDate monthStart = firstDateOfMonth(selectedYear, selectedMonth);
            const QDate monthEnd = lastDateOfMonth(selectedYear, selectedMonth);
            for (QDate date = monthStart; date.isValid() && date <= monthEnd; date = date.addDays(1)) {
                if (task.todo->recursOn(date, QTimeZone::systemTimeZone()) && shouldHighlight(mode, date)) {
                    addIndicator(date, mode == CalendarUtils::HighlightMode::Holiday);
                }
            }
        } else {
            const QDate dueDate = task.todo->dtDue().date();
            if (dueDate.year() == selectedYear && dueDate.month() == selectedMonth && shouldHighlight(mode, dueDate)) {
                addIndicator(dueDate, mode == CalendarUtils::HighlightMode::Holiday);
            }
        }
    }

    const QSignalBlocker blocker(ui->tableWidgetCalendar);
    ui->tableWidgetCalendar->setFirstDayOfWeek(locale.firstDayOfWeek());
    ui->tableWidgetCalendar->setSelectionMode(QCalendarWidget::SingleSelection);
    ui->tableWidgetCalendar->setSelectedDate(selectedDate);
    ui->tableWidgetCalendar->setCurrentPage(selectedYear, selectedMonth);
    ui->tableWidgetCalendar->setDateIndicators(indicators);
    ui->dayTimeline->setDate(selectedDate);
}

void MainWindow::setSelectedCalendarDate(const QDate &date)
{
    if (!date.isValid()) {
        return;
    }

    selectedDate = date;
    selectedMonth = selectedDate.month();
    selectedYear = selectedDate.year();
}

void MainWindow::SetApplicationFontSize(int fontsize)
{
    QFont itemFontSize =ui->tableWidgetCalendar->font();
    itemFontSize.setPixelSize(qBound(9, fontsize - 4, 24));
    ui->tableWidgetCalendar->setFont(itemFontSize);
}

void MainWindow::SetPreferences()
{
    DialogPreferences preferencesDialog(this,&currentPreferences);
    preferencesDialog.setModal(true);
    preferencesDialog.SetLableDescriptions();


    if (preferencesDialog.exec() == QDialog::Accepted ) {


        const int previousPlayAudio = currentPreferences.m_playAudio;
        playAudio=preferencesDialog.isPlayAudio();

        //get new default font sizes
        applicationFontSize=preferencesDialog.getApplicationFont();
        currentPreferences.m_defaultEarlyWarningDays = preferencesDialog.getDefaultEarlyWarningDays();
        currentPreferences.m_defaultAlarmMinutes = preferencesDialog.getDefaultAlarmMinutes();
        currentPreferences.m_dayViewTimeStart = preferencesDialog.getDayViewTimeStart();
        currentPreferences.m_dayViewTimeFinish = preferencesDialog.getDayViewTimeFinish();
        const bool previousKeepRunningInTray = currentPreferences.m_keepRunningInTray;
        currentPreferences.m_keepRunningInTray = preferencesDialog.isKeepRunningInTrayEnabled();
        ui->dayTimeline->setDayViewTimeRange(currentPreferences.m_dayViewTimeStart,
                                             currentPreferences.m_dayViewTimeFinish);

        setWindowTitle(tr("LXQt Organizer"));
        SetApplicationFontSize(applicationFontSize);
        refreshCalendarView();

        //reset preferences
        currentPreferences.m_playAudio=playAudio;
        currentPreferences.m_applicationFontSize=applicationFontSize;
        saveSettings();
        if (currentPreferences.m_keepRunningInTray != previousKeepRunningInTray) {
            Q_EMIT trayPreferenceChanged(currentPreferences.m_keepRunningInTray);
        }
        if (currentPreferences.m_playAudio != previousPlayAudio) {
            Q_EMIT reminderAudioPreferenceChanged(currentPreferences.m_playAudio == 1);
        }
    }
    SetApplicationFontSize(applicationFontSize);
}

void MainWindow::SetAccounts()
{
    const bool refreshedBeforeOpen = m_applicationContext.reloadCollections();
    if (!refreshedBeforeOpen) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not refresh accounts."));
    }

    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    DialogAccounts accountsDialog(this, catalog.get());
    accountsDialog.setModal(true);

    const int result = accountsDialog.exec();
    if ((result == QDialog::Accepted || accountsDialog.collectionsApplied())
            && !m_applicationContext.reloadCollections()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not reload collection settings."));
    }
    if (refreshedBeforeOpen || result == QDialog::Accepted || accountsDialog.collectionsApplied()) {
        refreshCollectionViews();
    }
}

void MainWindow::increaseFont()
{
    applicationFontSize=applicationFontSize+1;
    if (applicationFontSize>=36) applicationFontSize=36;
    currentPreferences.m_applicationFontSize=applicationFontSize;
    SetApplicationFontSize(applicationFontSize);
    }

void MainWindow::decreaseFont()
{
    applicationFontSize=applicationFontSize-1;
    if (applicationFontSize<=8) applicationFontSize=8;
    currentPreferences.m_applicationFontSize=applicationFontSize;
    SetApplicationFontSize(applicationFontSize);
}

void MainWindow::resetFont()
{
    applicationFontSize=18;
    currentPreferences.m_applicationFontSize=applicationFontSize;
    SetApplicationFontSize(applicationFontSize);
}

QDate MainWindow::CalculateEaster(int year)
{
    QDate easter;

    int Yr = year;
    int a = Yr % 19;
    int b = Yr / 100;
    int c = Yr % 100;
    int d = b / 4;
    int e = b % 4;
    int f = (b + 8) / 25;
    int g = (b - f + 1) / 3;
    int h = (19 * a + b - d - g + 15) % 30;
    int i = c / 4;
    int k = c % 4;
    int L = (32 + 2 * e + 2 * i - h - k) % 7;
    int m = (a + 11 * h + 22 * L) / 451;
    int month = (h + L - 7 * m + 114) / 31;
    int day = ((h + L - 7 * m + 114) % 31) + 1;

    easter.setDate(year,month,day);
    return easter;
}

void MainWindow::checkForBirthdaysNextSevenDays()
{
    DialogUpcomingBirthdays birthdayDialog(this,&contactList);
    birthdayDialog.setTitleTranslation(tr("Upcoming Birthdays (Next Seven Days)"));
    birthdayDialog.setModal(true);

    if (birthdayDialog.exec() == QDialog::Accepted ) {
    }
}

void MainWindow::checkAppointmentsNextSevenDays()
{
    DialogUpcomingSchedule scheduleDialog(this, m_appointmentReader, m_taskService, m_collectionService);

    scheduleDialog.setTitleTranslation(tr("Upcoming Schedule (Next Seven Days)"));
    scheduleDialog.setLabelUpcomingScheduleTranslation(tr("Upcoming Schedule For Date: "));
    scheduleDialog.setLocale(this->locale);
    scheduleDialog.setModal(true);

    if (scheduleDialog.exec() == QDialog::Accepted ) {
    }
}

QString MainWindow::chooseWritableCollection(CollectionKind kind, const QString &purpose, bool *ok)
{
    const CollectionSelection selection = writableCollectionSelection(kind, QString(), false);
    return CollectionPicker::chooseWritableCollection(this,
                                                      selection,
                                                      kind,
                                                      purpose,
                                                      tr("Organizer"),
                                                      tr("No writable calendar collection is available."),
                                                      tr("No writable address book collection is available."),
                                                      ok);
}

CollectionSelection MainWindow::writableCollectionSelection(CollectionKind kind,
                                                           const QString &currentCollectionId,
                                                           bool preferSelectedCollection) const
{
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    return CollectionPicker::writableCollectionSelection(*catalog,
                                                        kind,
                                                        selectedSidePanelKey,
                                                        currentCollectionId,
                                                        preferSelectedCollection);
}

void MainWindow::warnReadOnlyCollection(CollectionKind kind)
{
    QMessageBox::warning(this,
                         tr("Organizer"),
                         kind == CollectionKind::Calendar
                         ? tr("The selected calendar collection is not writable.")
                         : tr("The selected address book collection is not writable."));
}

QString MainWindow::storageFailureDetail(StorageStatus status) const
{
    switch (status) {
    case StorageStatus::Ok:
        return QString();
    case StorageStatus::InvalidHref:
        return tr("The storage item name is invalid.");
    case StorageStatus::NotFound:
        return tr("The item no longer exists in its collection.");
    case StorageStatus::ReadOnly:
        return tr("The collection is read-only or unavailable.");
    case StorageStatus::Conflict:
        return tr("The file was changed by another process.");
    case StorageStatus::ParseError:
        return tr("The file could not be parsed.");
    case StorageStatus::Unsupported:
        return tr("The item uses an unsupported format.");
    case StorageStatus::IoError:
        return tr("The file could not be read or written.");
    }
    return tr("The file could not be read or written.");
}

void MainWindow::showReadFailuresStatus(const QList<ReadFailure> &readFailures) const
{
    QList<ReadFailure> failures;
    appendUniqueReadFailures(failures, readFailures);
    if (failures.isEmpty() || !ui->statusBar) {
        return;
    }

    const QString detail = storageFailureDetail(failures.first().status);
    const QString message = detail.isEmpty()
            ? tr("%n item(s) could not be loaded.", nullptr, failures.size())
            : tr("%n item(s) could not be loaded. First error: %1", nullptr, failures.size()).arg(detail);
    ui->statusBar->showMessage(message, 10000);
}

QString MainWindow::operationFailureMessage(const QString &operation,
                                            const QString &item,
                                            StorageStatus status) const
{
    const QString detail = storageFailureDetail(status);
    if (detail.isEmpty()) {
        return tr("Could not %1 %2.").arg(operation, item);
    }
    return tr("Could not %1 %2. %3").arg(operation, item, detail);
}

QString MainWindow::moveFailureMessage(const QString &item, const MoveOutcome &result) const
{
    switch (result.status()) {
    case MoveStatus::Ok:
        return QString();
    case MoveStatus::SameCollectionFailed:
        return operationFailureMessage(tr("save"), item, result.storageStatus());
    case MoveStatus::DestinationCreateFailed:
        return tr("Could not save %1 in the destination collection. %2")
                .arg(item, storageFailureDetail(result.destinationCreateStatus()));
    case MoveStatus::SourceRemoveFailed: {
        QString message = tr("Could not remove the original %1 after copying it to the destination collection. %2")
                .arg(item, storageFailureDetail(result.sourceRemoveStatus()));
        if (result.destinationCleanupSucceeded()) {
            message += QLatin1Char(' ');
            message += tr("The destination copy was removed.");
        } else if (result.destinationCleanupAttempted()) {
            message += QLatin1Char(' ');
            message += tr("The destination copy could not be removed. %1")
                    .arg(storageFailureDetail(result.rollbackStatus().value_or(StorageStatus::IoError)));
        }
        return message;
    }
    case MoveStatus::RollbackFailed:
        return tr("Could not remove the original %1 after copying it to the destination collection. %2 The destination copy could not be removed. %3")
                .arg(item,
                     storageFailureDetail(result.sourceRemoveStatus()),
                     storageFailureDetail(result.rollbackStatus().value_or(StorageStatus::IoError)));
    }
    return operationFailureMessage(tr("save"), item, result.storageStatus());
}

QString MainWindow::appointmentSaveFailureMessage(const QString &item, const AppointmentSaveResult &result) const
{
    return moveFailureMessage(item, result);
}

QString MainWindow::importFailureMessage(const QString &items, int failed, StorageStatus status) const
{
    const QString detail = storageFailureDetail(status);
    if (detail.isEmpty()) {
        return tr("Could not import all %1. %n item(s) failed.", nullptr, failed).arg(items);
    }
    return tr("Could not import all %1. %n item(s) failed. %2", nullptr, failed).arg(items, detail);
}

QString MainWindow::collectionDisplayName(CollectionKind kind, const QString &collectionId) const
{
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    const QList<Collection> collections = kind == CollectionKind::Calendar
            ? catalog->calendarList()
            : catalog->addressBookList();
    for (const Collection &collection : collections) {
        if (collection.id == collectionId) {
            return collection.displayName;
        }
    }
    return collectionId;
}

CollectionSummary MainWindow::collectionSummary(CollectionKind kind, const QString &collectionId) const
{
    Collection collection;
    if (collectionForId(kind, collectionId, &collection)) {
        return {collection.id, collection.displayName, collection.color, collection.ignoreAlarms};
    }
    return {collectionId, collectionId, {}, false};
}

bool MainWindow::collectionForId(CollectionKind kind, const QString &collectionId, Collection *collection) const
{
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    const QList<Collection> collections = kind == CollectionKind::Calendar
            ? catalog->calendarList()
            : catalog->addressBookList();
    for (const Collection &candidate : collections) {
        if (candidate.id == collectionId) {
            if (collection) {
                *collection = candidate;
            }
            return true;
        }
    }
    return false;
}

void MainWindow::editDiscoveredCollectionMetadata(CollectionKind kind, const QString &collectionId)
{
    Collection collection;
    if (!collectionForId(kind, collectionId, &collection) || !collection.discovered) {
        return;
    }
    if (!m_collectionService.isMetadataWritable(kind, collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This collection is read-only or unavailable."));
        return;
    }

    QDialog dialog(this);
    Ui::CollectionMetadataDialog metadataUi;
    metadataUi.setupUi(&dialog);

    metadataUi.lineEditName->setText(collection.displayName);
    QColor selectedColor(collection.color);
    if (!selectedColor.isValid()) {
        selectedColor = QColor(CollectionUtils::defaultColor(kind));
    }
    metadataUi.colorButton->setColor(selectedColor);
    connect(metadataUi.buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(metadataUi.buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString name = metadataUi.lineEditName->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Collection name cannot be empty."));
        return;
    }

    const QString color = metadataUi.colorButton->color().name(QColor::HexRgb);
    const StorageStatus metadataStatus = m_collectionService.updateMetadata(kind, collectionId, name, color);
    if (metadataStatus != StorageStatus::Ok) {
        QMessageBox::warning(this,
                             tr("Organizer"),
                             tr("Could not write collection metadata: %1.")
                                 .arg(QString::fromLatin1(storageStatusName(metadataStatus))));
        return;
    }

    if (!m_applicationContext.reloadCollections()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not refresh accounts."));
        return;
    }
    refreshCollectionViews();
}

bool MainWindow::isCalendarCollectionVisible(const QString &collectionId) const
{
    return !hiddenCalendarCollectionIds.contains(collectionId);
}

bool MainWindow::isContactCollectionVisible(const QString &collectionId) const
{
    return !hiddenContactCollectionIds.contains(collectionId);
}

bool MainWindow::editTaskInDialog(TaskSnapshot *task,
                                  const QString &windowTitle,
                                  const QList<QPair<QString, QString>> &collectionOptions,
                                  int currentCollectionIndex,
                                  QString *collectionId)
{
    if (!task || task->todo.isNull()) {
        return false;
    }

    const QDate defaultDueDate = selectedDate;
    DialogTask::State dialogState;
    dialogState.data = CalendarEditorMapper::fromTaskSnapshot(*task, defaultDueDate, locale);
    dialogState.windowTitle = windowTitle;
    dialogState.collectionOptions = collectionOptions;
    dialogState.currentCollectionIndex = currentCollectionIndex;
    dialogState.locale = locale;

    DialogTask taskDialog(this, dialogState);
    if (taskDialog.exec() != QDialog::Accepted) {
        return false;
    }

    const TaskFields taskData = taskDialog.data();
    CalendarEditorMapper::applyToTaskSnapshot(task, taskData);
    if (collectionId) {
        *collectionId = taskData.collectionId;
    }
    return true;
}

bool MainWindow::deleteAppointmentWithPrompt(const AppointmentOccurrence &appointment)
{
    if (appointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load appointment."));
        refreshCalendarView();
        return false;
    }
    const bool recurrenceOccurrence = isRecurringAppointmentOccurrence(appointment);
    if (!canEditStoredAppointment(appointment) && !recurrenceOccurrence) {
        QMessageBox::information(this,
                                 tr("Organizer"),
                                 tr("Recurring appointments are read-only. Edit the calendar file in the application that created the recurrence."));
        refreshCalendarView();
        return false;
    }
    if (!m_collectionService.isCalendarWritable(appointment.ref.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This appointment belongs to a read-only or unavailable collection."));
        refreshCalendarView();
        return false;
    }

    QString summary = appointmentSummary(appointment);
    if (summary.isEmpty()) {
        summary = tr("selected appointment");
    }
    bool deleteSeries = false;
    if (recurrenceOccurrence) {
        QMessageBox scopeBox(this);
        scopeBox.setWindowTitle(tr("Organizer"));
        const bool rangeException = isThisAndFutureException(appointment);
        scopeBox.setText(rangeException
                         ? tr("This appointment changes this and future occurrences. Delete the entire series?")
                         : tr("Delete this occurrence or the entire series?"));
        QPushButton *occurrenceButton = rangeException
                ? nullptr
                : scopeBox.addButton(tr("This Occurrence"), QMessageBox::AcceptRole);
        QPushButton *seriesButton = scopeBox.addButton(tr("Entire Series"), QMessageBox::DestructiveRole);
        scopeBox.addButton(QMessageBox::Cancel);
        scopeBox.exec();
        QAbstractButton *clickedButton = scopeBox.clickedButton();
        if (clickedButton == seriesButton) {
            deleteSeries = true;
        } else if (rangeException || clickedButton != occurrenceButton) {
            return false;
        }
    }

    const QString message = recurrenceOccurrence && !deleteSeries
            ? tr("Delete this occurrence of \"%1\"?").arg(summary)
            : tr("Delete appointment \"%1\"?").arg(summary);
    const int answer = QMessageBox::warning(this,
                                            tr("Organizer"),
                                            message,
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return false;
    }

    auto future = recurrenceOccurrence && !deleteSeries
            ? m_calendarController->deleteAppointmentOccurrenceAsync(appointment)
            : m_calendarController->deleteAppointmentAsync(appointment.ref);
    watchFuture(this, future, [this](StorageStatus deleteStatus) {
        if (!operationSucceeded(deleteStatus)) {
            QMessageBox::warning(this, tr("Organizer"),
                                 operationFailureMessage(tr("delete"), tr("appointment"), deleteStatus));
            refreshCalendarView();
            return;
        }
        refreshCalendarView();
    });
    return true;
}

bool MainWindow::deleteAppointmentAfterCut(const AppointmentOccurrence &appointment)
{
    if (appointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        return false;
    }
    if (!canEditStoredAppointment(appointment)
            || !m_collectionService.isCalendarWritable(appointment.ref.storage.collectionId)) {
        return false;
    }
    watchFuture(this, m_calendarController->deleteAppointmentAsync(appointment.ref), [this](StorageStatus deleteStatus) {
        if (!operationSucceeded(deleteStatus)) {
            QMessageBox::warning(this, tr("Organizer"),
                                 operationFailureMessage(tr("remove the original"), tr("appointment after paste"), deleteStatus));
            refreshCalendarView();
        }
    });
    return true;
}

bool MainWindow::setAppointmentCompleted(const AppointmentOccurrence &appointment, bool completed)
{
    if (appointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load appointment."));
        refreshCalendarView();
        return false;
    }
    if (!canEditStoredAppointment(appointment)) {
        QMessageBox::information(this,
                                 tr("Organizer"),
                                 tr("Recurring appointments are read-only. Edit the calendar file in the application that created the recurrence."));
        refreshCalendarView();
        return false;
    }
    if (!m_collectionService.isCalendarWritable(appointment.ref.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This appointment belongs to a read-only or unavailable collection."));
        refreshCalendarView();
        return false;
    }

    EventFields appointmentData = m_calendarController->editorDataForOccurrence(appointment, locale);
    appointmentData.completed = completed;
    watchFuture(this,
                m_calendarController->saveAppointmentAsync(appointment, appointmentData, appointment.ref.storage.collectionId),
                [this](const AppointmentSaveResult &saveResult) {
        if (!appointmentSaveSucceeded(saveResult)) {
            QMessageBox::warning(this, tr("Organizer"), appointmentSaveFailureMessage(tr("appointment"), saveResult));
            refreshCalendarView();
            return;
        }
        refreshCalendarView();
    });
    return true;
}

void MainWindow::copyAppointmentToClipboard(const AppointmentOccurrence &appointment, bool cut)
{
    if (appointment.ref.storage.href.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        QMessageBox::information(this, tr("Organizer"), tr("Select an appointment to copy."));
        return;
    }
    if (cut && (!canEditStoredAppointment(appointment)
                || !m_collectionService.isCalendarWritable(appointment.ref.storage.collectionId))) {
        QMessageBox::warning(this, tr("Organizer"), tr("This appointment cannot be cut."));
        return;
    }

    clipboardAppointment = appointment;
    clipboardAppointmentCut = cut;
    updateClipboardActionState();
}

void MainWindow::copySelectedAppointmentToClipboard(bool cut)
{
    copyAppointmentToClipboard(ui->dayTimeline->selectedAppointment(), cut);
}

bool MainWindow::pasteAppointmentFromClipboard(const QDate &date, const QTime &startTime)
{
    if (!CalendarSnapshot::hasAppointmentSnapshot(clipboardAppointment)) {
        QMessageBox::information(this, tr("Organizer"), tr("No appointment has been copied."));
        return false;
    }

    const QDate targetDate = date.isValid()
            ? date
            : selectedDate;
    if (!targetDate.isValid()) {
        return false;
    }

    QString collectionId = clipboardAppointment.ref.storage.collectionId;
    if (!m_collectionService.isCalendarWritable(collectionId)) {
        const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::Calendar);
        if (collectionSelection.options.isEmpty()) {
            QMessageBox::warning(this, tr("Organizer"), tr("No writable calendar collection is available."));
            return false;
        }
        collectionId = collectionSelection.options.at(collectionSelection.currentIndex).second;
    }

    QTime targetStart = startTime.isValid() ? startTime : clipboardAppointment.start.time();
    QTime targetEnd = clipboardAppointment.end.time();
    if (!targetStart.isValid()) {
        targetStart = QTime(9, 0);
    }
    if (!targetEnd.isValid() || targetEnd <= clipboardAppointment.start.time()) {
        targetEnd = targetStart.addSecs(60 * 60);
    } else if (startTime.isValid()) {
        const int durationSeconds = clipboardAppointment.start.time().secsTo(targetEnd);
        targetEnd = targetStart.addSecs(qMax(15 * 60, durationSeconds));
    }
    if (!targetEnd.isValid() || targetEnd <= targetStart) {
        const int secondsToEndOfDay = targetStart.secsTo(QTime(23, 59, 59));
        if (secondsToEndOfDay < 15 * 60) {
            targetStart = QTime(23, 45);
            targetEnd = QTime(23, 59, 59);
        } else {
            targetEnd = targetStart.addSecs(qMin(60 * 60, secondsToEndOfDay));
        }
    }

    EventFields appointmentData = m_calendarController->editorDataForOccurrence(clipboardAppointment, locale);
    appointmentData.date = targetDate;
    appointmentData.startTime = targetStart;
    appointmentData.endTime = targetEnd;
    if (!isConcreteRecurringAppointmentOccurrence(clipboardAppointment)) {
        appointmentData.recurrenceRule =
                CalendarEditorMapper::appointmentRecurrenceRule(clipboardAppointment,
                                                                targetDate.addMonths(1),
                                                                static_cast<int>(locale.firstDayOfWeek()));
    }
    appointmentData.collectionId = collectionId;
    setSelectedCalendarDate(targetDate);
    const bool cut = clipboardAppointmentCut;
    const AppointmentOccurrence originalAppointment = clipboardAppointment;
    watchFuture(this, m_calendarController->addAppointmentAsync(appointmentData), [this, cut, originalAppointment](StorageStatus addStatus) {
        if (!operationSucceeded(addStatus)) {
            QMessageBox::warning(this, tr("Organizer"),
                                 operationFailureMessage(tr("paste"), tr("appointment"), addStatus));
            refreshCalendarView();
            return;
        }
        if (cut) {
            clipboardAppointment = AppointmentOccurrence();
            clipboardAppointmentCut = false;
            deleteAppointmentAfterCut(originalAppointment);
        }
        refreshCalendarView();
        updateClipboardActionState();
    });
    return true;
}

bool MainWindow::deleteSelectedTaskWithPrompt()
{
    const QModelIndex index = ui->listViewDay->currentIndex();
    if (!index.isValid()) {
        QMessageBox::information(this, tr("Organizer"), tr("Select a task or appointment to delete."));
        return false;
    }

    const QModelIndex sourceIndex = proxyModelTasks->mapToSource(index);
    if (!sourceIndex.isValid()) {
        QMessageBox::information(this, tr("Organizer"), tr("Select a task or appointment to delete."));
        return false;
    }

    const TaskSnapshot task = taskListModel->getTaskSnapshot(sourceIndex.row());
    if (!task.storage.isValid() || task.todo.isNull()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load task."));
        refreshCalendarView();
        return false;
    }
    if (!m_collectionService.isCalendarWritable(task.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This task belongs to a read-only or unavailable collection."));
        refreshCalendarView();
        return false;
    }

    QString summary = task.todo->summary();
    if (summary.isEmpty()) {
        summary = tr("selected task");
    }
    const int answer = QMessageBox::warning(this,
                                            tr("Organizer"),
                                            tr("Delete task \"%1\"?").arg(summary),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return false;
    }

    watchFuture(this, m_taskController->deleteTaskAsync(task), [this](StorageStatus deleteStatus) {
        if (!operationSucceeded(deleteStatus)) {
            QMessageBox::warning(this, tr("Organizer"),
                                 operationFailureMessage(tr("delete"), tr("task"), deleteStatus));
            refreshCalendarView();
            return;
        }
        refreshCalendarView();
    });
    return true;
}

void MainWindow::updateCollectionActionState()
{
    bool hasWritableCalendar = false;
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    for (const Collection &collection : catalog->calendarList()) {
        if (collection.isWritable()) {
            hasWritableCalendar = true;
            break;
        }
    }

    bool hasWritableAddressBook = false;
    for (const Collection &collection : catalog->addressBookList()) {
        if (collection.isWritable()) {
            hasWritableAddressBook = true;
            break;
        }
    }

    ui->actionNew_Appointment->setEnabled(hasWritableCalendar);
    ui->actionNew_Task->setEnabled(hasWritableCalendar);
    ui->actionImport_Appointments->setEnabled(hasWritableCalendar);

    ui->actionNew_Contact->setEnabled(hasWritableAddressBook);
    ui->actionImport_Contacts->setEnabled(hasWritableAddressBook);
    const bool contactsTab = ui->tabWidget->currentWidget() == ui->tabContacts;
    const bool hasWritableCollection = contactsTab ? hasWritableAddressBook : hasWritableCalendar;
    ui->actionDelete->setEnabled(hasWritableCollection);
    updateClipboardActionState();
}

void MainWindow::updateClipboardActionState()
{
    const bool calendarTab = ui->tabWidget->currentWidget() == ui->tabCalendar;
    const AppointmentOccurrence selectedAppointment = ui->dayTimeline->selectedAppointment();
    const bool hasSelectedAppointment = calendarTab
            && !selectedAppointment.ref.storage.href.isEmpty()
            && CalendarSnapshot::hasAppointmentSnapshot(selectedAppointment);
    const bool canCutAppointment = hasSelectedAppointment
            && canEditStoredAppointment(selectedAppointment)
            && m_collectionService.isCalendarWritable(selectedAppointment.ref.storage.collectionId);

    ui->actionCut->setEnabled(canCutAppointment);
    ui->actionCopy->setEnabled(hasSelectedAppointment);
    ui->actionPaste->setEnabled(calendarTab && CalendarSnapshot::hasAppointmentSnapshot(clipboardAppointment));
}

void MainWindow::updateStatusItemCount()
{
    if (!ui->itemCountLabel) {
        return;
    }

    if (ui->tabWidget->currentWidget() == ui->tabContacts) {
        const ContactSnapshot contact = selectedContactFromView();
        if (!contact.addressee().isEmpty()) {
            ui->itemCountLabel->setText(selectedContactStatusText(contact));
            return;
        }

        const int count = proxyModelContacts ? proxyModelContacts->rowCount() : 0;
        ui->itemCountLabel->setText(tr("%n contact(s)", nullptr, count));
        return;
    }

    const AppointmentOccurrence appointment = ui->dayTimeline->selectedAppointment();
    if (CalendarSnapshot::hasAppointmentSnapshot(appointment) && !appointment.ref.storage.href.isEmpty()) {
        ui->itemCountLabel->setText(selectedAppointmentStatusText(appointment));
        return;
    }

    const TaskSnapshot task = selectedTaskSnapshot();
    if (!task.todo.isNull()) {
        ui->itemCountLabel->setText(selectedTaskStatusText(task));
        return;
    }

    const int taskCount = proxyModelTasks ? proxyModelTasks->rowCount() : 0;
    const int appointmentCount = getSortedDayList(selectedDate).size();
    ui->itemCountLabel->setText(tr("%1 appointment(s), %2 task(s)").arg(appointmentCount).arg(taskCount));
}

TaskSnapshot MainWindow::selectedTaskSnapshot() const
{
    if (!ui->listViewDay || !ui->listViewDay->selectionModel() || !proxyModelTasks || !taskListModel) {
        return {};
    }

    const QModelIndex index = ui->listViewDay->currentIndex();
    if (!index.isValid() || !ui->listViewDay->selectionModel()->isSelected(index)) {
        return {};
    }

    const QModelIndex sourceIndex = proxyModelTasks->mapToSource(index);
    return sourceIndex.isValid() ? taskListModel->getTaskSnapshot(sourceIndex.row()) : TaskSnapshot();
}

ContactSnapshot MainWindow::selectedContactFromView(bool *hasSelection) const
{
    if (hasSelection) {
        *hasSelection = false;
    }

    if (!ui->tableViewContacts || !ui->tableViewContacts->selectionModel() || !proxyModelContacts || !contactModel) {
        return {};
    }

    const QModelIndex index = ui->tableViewContacts->currentIndex();
    if (!index.isValid() || !ui->tableViewContacts->selectionModel()->isSelected(index)) {
        return {};
    }

    const QModelIndex sourceIndex = proxyModelContacts->mapToSource(index);
    if (sourceIndex.isValid() && hasSelection) {
        *hasSelection = true;
    }
    return sourceIndex.isValid() ? contactModel->getContactSnapshot(sourceIndex.row()) : ContactSnapshot();
}

ContactSnapshot MainWindow::selectedContactFromView() const
{
    return selectedContactFromView(nullptr);
}

ContactSnapshot MainWindow::selectedContactFromView(const QString &emptySelectionMessage, bool *hasSelection)
{
    bool selectionFound = false;
    const ContactSnapshot contact = selectedContactFromView(&selectionFound);
    if (!selectionFound) {
        QMessageBox::information(this, tr("Organizer"), emptySelectionMessage);
    }
    if (hasSelection) {
        *hasSelection = selectionFound;
    }
    return contact;
}

QString MainWindow::selectedAppointmentStatusText(const AppointmentOccurrence &appointment) const
{
    const QString collectionName = collectionDisplayName(CollectionKind::Calendar, appointment.ref.storage.collectionId);
    return tr("Calendar: %1 | %2").arg(collectionName,
                                       recurrenceStatusText(
                                               CalendarEditorMapper::appointmentRecurrenceRule(
                                                       appointment,
                                                       QDate(),
                                                       static_cast<int>(locale.firstDayOfWeek())),
                                               locale));
}

QString MainWindow::selectedTaskStatusText(const TaskSnapshot &task) const
{
    QStringList parts;
    const QString collectionName = collectionDisplayName(CollectionKind::Calendar, task.storage.collectionId);
    parts.append(tr("Calendar: %1").arg(collectionName));

    if (!task.todo.isNull() && task.todo->hasDueDate() && task.todo->dtDue().isValid()) {
        parts.append(tr("Due: %1").arg(locale.toString(task.todo->dtDue().date(), QLocale::ShortFormat)));
    }
    if (!task.todo.isNull()) {
        const TaskDisplaySnapshot display = CalendarSnapshot::taskDisplaySnapshot(task);
        parts.append(display.completed ? tr("Completed") : tr("Open"));
        parts.append(priorityStatusText(display.priority));
        parts.append(recurrenceStatusText(CalendarSnapshot::taskRecurrenceRule(
                                                  task,
                                                  QDate(),
                                                  static_cast<int>(locale.firstDayOfWeek())),
                                          locale));
    }

    return parts.join(QStringLiteral(" | "));
}

QString MainWindow::selectedContactStatusText(const ContactSnapshot &contact) const
{
    const QString collectionName = collectionDisplayName(CollectionKind::AddressBook, contact.storage.collectionId);
    return tr("Address Book: %1").arg(collectionName);
}

void MainWindow::updateStatusSelectedDate()
{
    if (!selectedDateLabel) {
        return;
    }

    selectedDateLabel->setText(locale.toString(selectedDate, QLocale::LongFormat));
}

void MainWindow::gotoNextMonth()
{
    setSelectedCalendarDate(QDate(selectedDate.year(), selectedDate.month(), 1).addMonths(1));
    refreshCalendarView();
}

void MainWindow::gotoPreviousMonth()
{
    setSelectedCalendarDate(QDate(selectedDate.year(), selectedDate.month(), 1).addMonths(-1));
    refreshCalendarView();
}

void MainWindow::gotoToday()
{
    setSelectedCalendarDate(QDate::currentDate());
    refreshCalendarView();
}

bool MainWindow::moveSelectedDateBy(int days)
{
    const QDate targetDate = selectedDate.addDays(days);
    if (!targetDate.isValid()) {
        return false;
    }

    setSelectedCalendarDate(targetDate);
    refreshCalendarView();
    return true;
}

bool MainWindow::hasSelectedCalendarItem() const
{
    const AppointmentOccurrence appointment = ui->dayTimeline->selectedAppointment();
    return (!appointment.ref.storage.href.isEmpty() && CalendarSnapshot::hasAppointmentSnapshot(appointment))
            || !selectedTaskSnapshot().todo.isNull();
}

void MainWindow::clearSelectedCalendarItem()
{
    ui->dayTimeline->clearSelection();
    ui->listViewDay->clearSelection();
    updateClipboardActionState();
    updateStatusItemCount();
}

bool MainWindow::editSelectedCalendarItem()
{
    const AppointmentOccurrence appointment = ui->dayTimeline->selectedAppointment();
    if (!appointment.ref.storage.href.isEmpty() && CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        UpdateAppointment(appointment);
        return true;
    }

    const TaskSnapshot task = selectedTaskSnapshot();
    if (!task.todo.isNull()) {
        EditTask(task);
        return true;
    }

    return false;
}

bool MainWindow::toggleSelectedCalendarItemCompleted()
{
    const AppointmentOccurrence appointment = ui->dayTimeline->selectedAppointment();
    if (!appointment.ref.storage.href.isEmpty() && CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        return setAppointmentCompleted(appointment,
                                       !CalendarSnapshot::appointmentDisplaySnapshot(appointment).completed);
    }

    if (!ui->listViewDay || !proxyModelTasks || !taskListModel) {
        return false;
    }

    QItemSelectionModel *selectionModel = ui->listViewDay->selectionModel();
    const QModelIndex index = ui->listViewDay->currentIndex();
    if (!selectionModel || !index.isValid() || !selectionModel->isSelected(index)) {
        return false;
    }

    const QModelIndex sourceIndex = proxyModelTasks->mapToSource(index);
    if (!sourceIndex.isValid()) {
        return false;
    }

    const bool completed = taskListModel->index(sourceIndex.row(), 0).data(Qt::CheckStateRole).toInt() == Qt::Checked;
    return taskListModel->setData(taskListModel->index(sourceIndex.row(), 0),
                                  completed ? Qt::Unchecked : Qt::Checked,
                                  Qt::CheckStateRole);
}

bool MainWindow::deleteSelectedCalendarItem()
{
    const AppointmentOccurrence appointment = ui->dayTimeline->selectedAppointment();
    if (!appointment.ref.storage.href.isEmpty() && CalendarSnapshot::hasAppointmentSnapshot(appointment)) {
        return deleteAppointmentWithPrompt(appointment);
    }

    return deleteSelectedTaskWithPrompt();
}

bool MainWindow::selectAdjacentCalendarItem(int delta)
{
    if (delta == 0) {
        return false;
    }

    const QDate date = selectedDate;
    if (!date.isValid()) {
        return false;
    }
    if (!ui->listViewDay || !proxyModelTasks || !taskListModel) {
        return false;
    }

    struct CalendarItem {
        enum class Type {
            Appointment,
            Task
        };

        Type type;
        QTime sortTime;
        AppointmentOccurrence appointment;
        TaskSnapshot task;
        QModelIndex taskIndex;
    };

    QList<CalendarItem> items;
    for (const AppointmentOccurrence &appointment : getSortedDayList(date)) {
        CalendarItem item;
        item.type = CalendarItem::Type::Appointment;
        item.sortTime = appointment.start.time();
        item.appointment = appointment;
        items.append(item);
    }

    for (int row = 0; row < proxyModelTasks->rowCount(); ++row) {
        const QModelIndex proxyIndex = proxyModelTasks->index(row, 1);
        const QModelIndex sourceIndex = proxyModelTasks->mapToSource(proxyIndex);
        if (!sourceIndex.isValid()) {
            continue;
        }

        const TaskSnapshot task = taskListModel->getTaskSnapshot(sourceIndex.row());
        if (!taskOccursOn(task, date)) {
            continue;
        }

        CalendarItem item;
        item.type = CalendarItem::Type::Task;
        item.sortTime = taskSortTime(task);
        item.task = task;
        item.taskIndex = proxyIndex;
        items.append(item);
    }

    if (items.isEmpty()) {
        return false;
    }

    std::sort(items.begin(), items.end(), [](const CalendarItem &first, const CalendarItem &second) {
        if (first.sortTime != second.sortTime) {
            return first.sortTime < second.sortTime;
        }
        return static_cast<int>(first.type) < static_cast<int>(second.type);
    });

    int currentIndex = -1;
    const AppointmentOccurrence selectedAppointment = ui->dayTimeline->selectedAppointment();
    const TaskSnapshot currentTask = selectedTaskSnapshot();
    for (int i = 0; i < items.size(); ++i) {
        const CalendarItem &item = items.at(i);
        if (item.type == CalendarItem::Type::Appointment
                && CalendarSnapshot::hasAppointmentSnapshot(selectedAppointment)
                && sameOccurrence(item.appointment, selectedAppointment)) {
            currentIndex = i;
            break;
        }
        if (item.type == CalendarItem::Type::Task
                && !currentTask.todo.isNull()
                && sameTask(item.task, currentTask)) {
            currentIndex = i;
            break;
        }
    }

    const int nextIndex = currentIndex < 0
            ? (delta > 0 ? 0 : items.size() - 1)
            : (currentIndex + delta + items.size()) % items.size();
    const CalendarItem item = items.at(nextIndex);
    if (item.type == CalendarItem::Type::Appointment) {
        return ui->dayTimeline->selectAppointment(item.appointment);
    }

    QItemSelectionModel *selectionModel = ui->listViewDay->selectionModel();
    if (!selectionModel) {
        return false;
    }

    selectionModel->setCurrentIndex(item.taskIndex,
                                    QItemSelectionModel::ClearAndSelect
                                    | QItemSelectionModel::Rows);
    ui->listViewDay->scrollTo(item.taskIndex, QAbstractItemView::EnsureVisible);
    return true;
}

bool MainWindow::handleCalendarKeyPress(QKeyEvent *event)
{
    if (!event || ui->tabWidget->currentWidget() != ui->tabCalendar) {
        return false;
    }

    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    if (modifiers == Qt::ControlModifier && key == Qt::Key_Up) {
        return selectAdjacentCalendarItem(-1);
    }
    if (modifiers == Qt::ControlModifier && key == Qt::Key_Down) {
        return selectAdjacentCalendarItem(1);
    }
    if (modifiers != Qt::NoModifier) {
        return false;
    }

    switch (key) {
    case Qt::Key_Escape:
        if (!hasSelectedCalendarItem()) {
            return false;
        }
        clearSelectedCalendarItem();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return editSelectedCalendarItem();
    case Qt::Key_Space:
        return toggleSelectedCalendarItemCompleted();
    case Qt::Key_Delete:
        return deleteSelectedCalendarItem();
    case Qt::Key_Left:
        return hasSelectedCalendarItem() ? false : moveSelectedDateBy(-1);
    case Qt::Key_Right:
        return hasSelectedCalendarItem() ? false : moveSelectedDateBy(1);
    case Qt::Key_Up:
        return hasSelectedCalendarItem() ? false : moveSelectedDateBy(-7);
    case Qt::Key_Down:
        return hasSelectedCalendarItem() ? false : moveSelectedDateBy(7);
    default:
        return false;
    }
}

void MainWindow::AddHolidaysToHolidayList(int year)
{
    holidayList.clear();

    Holiday h1;
    h1.m_id=1;
    h1.m_name=tr("Christmas");
    h1.m_date=QDate(year,12,25).toString();
    h1.m_addToCalendar=1;
    holidayList.append(h1);

    Holiday h2;
    h2.m_id=2;
    h2.m_name=tr("Boxing Day");
    h2.m_date=QDate(year,12,26).toString();
    h2.m_addToCalendar=1;
    holidayList.append(h2);

    Holiday h3;
    h3.m_id=3;
    h3.m_name=tr("New Year's Day");
    h3.m_date=QDate(year,1,1).toString();
    h3.m_addToCalendar=1;
    holidayList.append(h3);

    QDate easterSunday =CalculateEaster(year);

    Holiday h4;
    h4.m_id=4;
    h4.m_name=tr("Easter");
    h4.m_date=easterSunday.toString();
    h4.m_addToCalendar=1;
    holidayList.append(h4);

    Holiday h5;
    h5.m_id=5;
    h5.m_name=tr("Good Friday");
    h5.m_date=easterSunday.addDays(-2).toString();
    h5.m_addToCalendar=1;
    holidayList.append(h5);

    Holiday h6;
    h6.m_id=6;
    h6.m_name=tr("Easter Monday");
    h6.m_date=easterSunday.addDays(1).toString();
    h6.m_addToCalendar=1;
    holidayList.append(h6);

    Holiday h7;
    h7.m_id=7;
    h7.m_name=tr("May Bank Holiday");

    QDate firstMondayMay(year, 5, 1);

    while (firstMondayMay.dayOfWeek() != Qt::Monday)
            firstMondayMay = firstMondayMay.addDays(1);

    h7.m_date=firstMondayMay.toString();
    h7.m_addToCalendar=1;
    holidayList.append(h7);

    //Days in May

    int daysInMay = QDate(year,5,1).daysInMonth();
    int plusDays=0;

    if (firstMondayMay.day()+28<=daysInMay){

        plusDays =28;
    }
    else {
        plusDays=21;
    }


    Holiday h8;
    h8.m_id=8;
    h8.m_name=tr("Spring Bank Holiday");
    QDate springbank =firstMondayMay.addDays(plusDays);

    if (springbank.isValid())
    {
        h8.m_date=springbank.toString();
        h8.m_addToCalendar=1;
        holidayList.append(h8);
    }   

    Holiday h9;
    h9.m_id=9;
    h9.m_name=tr("Summer Bank Holiday");

    QDate firstMondayAug(year, 8, 1);

    while (firstMondayAug.dayOfWeek() != Qt::Monday)
            firstMondayAug = firstMondayAug.addDays(1);

    int daysInAugust = QDate(year,8,1).daysInMonth();
    if (firstMondayAug.day()+28<=daysInAugust){

        plusDays =28;
    }
    else {
        plusDays=21;
    }

    QDate summerBankHol =firstMondayAug.addDays(plusDays);

    if(summerBankHol.isValid())
    {
        h9.m_date=summerBankHol.toString();
        h9.m_addToCalendar=1;
        holidayList.append(h9);
    }
}

void MainWindow::configureContactDialog(DialogContact &contactDialog,
                                        const QString &title,
                                        const CollectionSelection &collectionSelection) const
{
    contactDialog.setDialogTitleTranslation(title);
    contactDialog.setFirstNameTranslation(tr("First Name"));
    contactDialog.setMidNameTranslation(tr("Middle Names"));
    contactDialog.setLastNameTranslation(tr("Last Name"));
    contactDialog.setEmailTranslation(tr("Email"));
    contactDialog.setCollectionTranslation(tr("Collection"));
    contactDialog.setStreetTranslation(tr("Street"));
    contactDialog.setDistrictTranslation(tr("District"));
    contactDialog.setCityTranslation(tr("City"));
    contactDialog.setCountyTranslation(tr("County"));
    contactDialog.setPostcodeTranslation(tr("Postcode"));
    contactDialog.setCountryTranslation(tr("Country"));
    contactDialog.setTelephoneTranslation(tr("Phone"));

    contactDialog.setBornOnTranslation(tr("Born On"));
    contactDialog.setBirthdayUnknownTranslation(tr("Birthday Unknown"));
    contactDialog.setAddToCalendarTranslation(tr("Add To Calendar"));

    contactDialog.setLabelTranslations();
    contactDialog.setCollectionOptions(collectionSelection.options, collectionSelection.currentIndex);
    contactDialog.setModal(true);
}

void MainWindow::NewContact()
{
    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::AddressBook);
    if (collectionSelection.options.isEmpty()) {
        QMessageBox::warning(this, tr("Organizer"), tr("No writable address book collection is available."));
        return;
    }

    DialogContact contactDialog(this);
    configureContactDialog(contactDialog, tr("New Contact"), collectionSelection);

    if (contactDialog.exec() == QDialog::Accepted ) {
        const ContactEditorData contactData = contactDialog.data();
        ContactSnapshot item = ContactEditorMapper::contactFromEditorData(contactData);

        const QString collectionId = contactData.collectionId;
        watchFuture(this, m_contactController->addContactAsync(item, collectionId), [this](const ContactService::ContactSaveResult &saveResult) {
            if (!saveResult.isOk()) {
                QMessageBox::warning(this, tr("Organizer"), operationFailureMessage(tr("save"), tr("contact"), saveResult.status));
                return;
            }
            contactList.append(saveResult.snapshot);
            updateContactDependentViews();
        });
    }
    updateContactDependentViews();

}

void MainWindow::UpdateContact(const ContactSnapshot &selectedContact)
{
    ContactSnapshot currentContact = selectedContact;
    if (currentContact.addressee().isEmpty()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not load contact."));
        refreshContactsView();
        return;
    }
    if (!m_collectionService.isAddressBookWritable(currentContact.storage.collectionId)) {
        QMessageBox::warning(this, tr("Organizer"), tr("This contact belongs to a read-only or unavailable collection."));
        refreshContactsView();
        return;
    }
    const CollectionSelection collectionSelection = writableCollectionSelection(CollectionKind::AddressBook,
                                                                               currentContact.storage.collectionId);

    ContactEditorData initialData = ContactEditorMapper::fromContact(currentContact);
    initialData.collectionId = currentContact.storage.collectionId;
    DialogContact contactDialog(this);
    configureContactDialog(contactDialog, tr("Edit Contact"), collectionSelection);
    contactDialog.setData(initialData);

    if (contactDialog.exec() == QDialog::Accepted ) {
        const ContactEditorData contactData = contactDialog.data();
        currentContact = ContactEditorMapper::applyToContact(currentContact, contactData);

        const QString destinationCollectionId = contactData.collectionId.isEmpty()
                ? currentContact.storage.collectionId
                : contactData.collectionId;
        const bool moving = destinationCollectionId != currentContact.storage.collectionId;
        if (moving && !m_collectionService.isAddressBookWritable(destinationCollectionId)) {
            warnReadOnlyCollection(CollectionKind::AddressBook);
            refreshContactsView();
            return;
        }

        if (moving) {
            watchFuture(this,
                        m_contactController->moveContactAsync(currentContact, destinationCollectionId),
                        [this](const ContactService::ContactMoveResult &moveResult) {
                if (!moveResult.succeededAndCleanedUp()) {
                    QMessageBox::warning(this, tr("Organizer"), moveFailureMessage(tr("contact"), moveResult.move));
                    refreshContactsView();
                    return;
                }
                refreshContactsView();
            });
            return;
        }
        watchFuture(this, m_contactController->updateContactAsync(currentContact), [this](const ContactService::ContactSaveResult &updateResult) {
            if (!updateResult.isOk()) {
                QMessageBox::warning(this, tr("Organizer"),
                                     operationFailureMessage(tr("save"), tr("contact"), updateResult.status));
                refreshContactsView();
                return;
            }
            refreshContactsView();
        });
        return;
    }
    updateContactDependentViews();
}

void MainWindow::updateContactModel()
{
    flagQuickView=false;
    ui->actionQuick_Full_View->setChecked(flagQuickView);

    contactModel->clearAllContacts();

    for (const ContactSnapshot &c : contactList)
    {
        if (!isContactCollectionVisible(c.storage.collectionId)) {
            continue;
        }

        contactModel->addContactSnapshot(c);
    }
    proxyModelContacts->setSourceModel(contactModel);
    ui->tableViewContacts->setModel(proxyModelContacts);
    if (QItemSelectionModel *selectionModel = ui->tableViewContacts->selectionModel()) {
        connect(selectionModel, &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &) {
            updateStatusItemCount();
        }, Qt::UniqueConnection);
    }
    ui->tableViewContacts->sortByColumn(2, Qt::AscendingOrder); //sort on lastname
    ui->tableViewContacts->horizontalHeader()->setEditTriggers(QAbstractItemView::NoEditTriggers);
    setContactDetailsVisible(flagQuickView);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(12, QHeaderView::ResizeToContents);
    ui->tableViewContacts->setColumnWidth(0, 140);
    ui->tableViewContacts->setColumnWidth(2, 140);
    ui->tableViewContacts->setColumnWidth(6, 130);
    ui->tableViewContacts->setColumnWidth(10, 130);
    updateViewToggleAction();
    updateStatusItemCount();
}

void MainWindow::setContactDetailsVisible(bool visible)
{
    ui->tableViewContacts->setColumnHidden(1, !visible);  // middle names
    ui->tableViewContacts->setColumnHidden(4, !visible);  // street
    ui->tableViewContacts->setColumnHidden(5, !visible);  // district
    ui->tableViewContacts->setColumnHidden(7, !visible);  // county
    ui->tableViewContacts->setColumnHidden(8, !visible);  // postcode
    ui->tableViewContacts->setColumnHidden(9, !visible);  // country
    ui->tableViewContacts->setColumnHidden(11, !visible); // birthday
}

void MainWindow::updateViewToggleAction()
{
    if (ui->tabWidget->currentWidget() == ui->tabContacts) {
        ui->actionQuick_Full_View->setChecked(flagQuickView);
        ui->actionQuick_Full_View->setText(tr("Full View"));
        ui->actionQuick_Full_View->setToolTip(flagQuickView ? tr("Show full contact view") : tr("Show quick contact view"));
        return;
    }

    ui->actionQuick_Full_View->setChecked(flagDayListVisible);
    ui->actionQuick_Full_View->setText(tr("Tasks"));
    ui->actionQuick_Full_View->setToolTip(flagDayListVisible ? tr("Hide tasks") : tr("Show tasks"));
}

void MainWindow::showCurrentFindBar()
{
    findVisible = true;
    updateFindBarVisibility();
    ui->lineEditAppointmentFind->setFocus(Qt::ShortcutFocusReason);
    ui->lineEditAppointmentFind->selectAll();
}

void MainWindow::updateFindBarVisibility()
{
    ui->widgetAppointmentFindBar->setVisible(findVisible);
}

void MainWindow::hideFindBar()
{
    findVisible = false;
    ui->labelAppointmentFindStatus->clear();
    updateFindBarVisibility();
}

void MainWindow::findInCurrentTab(bool forward)
{
    if (!findVisible) {
        showCurrentFindBar();
    }
    const QString needle = ui->lineEditAppointmentFind->text();
    if (needle.isEmpty()) {
        ui->lineEditAppointmentFind->setFocus(Qt::ShortcutFocusReason);
        return;
    }

    const bool hit = ui->tabWidget->currentWidget() == ui->tabContacts
            ? findContact(needle, forward)
            : findAppointment(needle, forward);
    ui->labelAppointmentFindStatus->setText(hit ? QString() : tr("No more items"));
}

bool MainWindow::findAppointment(const QString &needle, bool forward)
{
    const QString needleLower = needle.toLower();
    QList<CalendarObject> matchingItems;
    for (const CalendarObject &item : m_appointmentReader.calendarObjectSummaries()) {
        const CalendarObjectDisplaySummary display = CalendarSnapshot::calendarObjectDisplaySummary(item);
        if (isCalendarCollectionVisible(item.storage.collectionId) && calendarItemMatchesText(display, needleLower)) {
            matchingItems.append(item);
        }
    }
    if (matchingItems.isEmpty()) {
        return false;
    }

    auto matchingOccurrences = [&matchingItems](const QDate &windowStart, const QDate &windowEnd) {
        QList<AppointmentOccurrence> results;
        for (const CalendarObject &item : matchingItems) {
            results.append(AppointmentOccurrences::occurrenceSnapshots(CalendarSnapshot::calendarForObject(item),
                                                                       item.storage,
                                                                       item.uid,
                                                                       windowStart,
                                                                       windowEnd));
        }
        std::sort(results.begin(), results.end(), [](const AppointmentOccurrence &first, const AppointmentOccurrence &second) {
            const QDate firstDate = first.start.date();
            const QDate secondDate = second.start.date();
            if (firstDate != secondDate) {
                return firstDate < secondDate;
            }
            return appointmentStartsBefore(first, second);
        });
        return results;
    };

    const AppointmentOccurrence currentSelected = ui->dayTimeline->selectedAppointment();
    const bool haveCurrent = CalendarSnapshot::hasAppointmentSnapshot(currentSelected);
    const QDate startDate = selectedDate.isValid() ? selectedDate : QDate::currentDate();

    QList<AppointmentOccurrence> sameDay = matchingOccurrences(startDate, startDate);
    if (!sameDay.isEmpty()) {
        int startIndex = forward ? 0 : sameDay.size() - 1;
        for (int i = 0; i < sameDay.size(); ++i) {
            if (haveCurrent && sameOccurrence(sameDay[i], currentSelected)) {
                startIndex = forward ? i + 1 : i - 1;
                break;
            }
        }

        const int step = forward ? 1 : -1;
        for (int i = startIndex; i >= 0 && i < sameDay.size(); i += step) {
            if (ui->dayTimeline->selectAppointment(sameDay[i])) {
                return true;
            }
        }
    }

    const QDate scanBoundary = forward
            ? startDate.addYears(10)
            : startDate.addYears(-10);
    QDate cursor = forward ? startDate.addDays(1) : startDate.addDays(-1);
    int span = 1;
    while (forward ? cursor <= scanBoundary : cursor >= scanBoundary) {
        QDate windowStart;
        QDate windowEnd;
        if (forward) {
            windowStart = cursor;
            windowEnd = cursor.addDays(span - 1);
            if (windowEnd > scanBoundary) windowEnd = scanBoundary;
        } else {
            windowEnd = cursor;
            windowStart = cursor.addDays(-(span - 1));
            if (windowStart < scanBoundary) windowStart = scanBoundary;
        }

        QList<AppointmentOccurrence> windowList = matchingOccurrences(windowStart, windowEnd);
        if (!forward) {
            std::reverse(windowList.begin(), windowList.end());
        }
        for (const AppointmentOccurrence &a : windowList) {
            const QDate hitDate = a.start.date();
            setSelectedCalendarDate(hitDate);
            refreshCalendarView();
            ui->dayTimeline->selectAppointment(a);
            return true;
        }

        if (forward) {
            cursor = windowEnd.addDays(1);
        } else {
            cursor = windowStart.addDays(-1);
        }
        if (windowList.isEmpty() && span < 4096) span *= 2;
    }

    return false;
}

bool MainWindow::contactRowMatches(int sourceRow, const QString &needleLower) const
{
    if (sourceRow < 0 || !contactModel || sourceRow >= contactModel->rowCount()) {
        return false;
    }
    const int cols = contactModel->columnCount();
    for (int c = 0; c < cols; ++c) {
        const QVariant v = contactModel->data(contactModel->index(sourceRow, c), Qt::DisplayRole);
        if (v.toString().toLower().contains(needleLower)) {
            return true;
        }
    }
    return false;
}

bool MainWindow::findContact(const QString &needle, bool forward)
{
    if (!proxyModelContacts || proxyModelContacts->rowCount() == 0) {
        return false;
    }
    const QString needleLower = needle.toLower();
    const int rows = proxyModelContacts->rowCount();
    const QModelIndex currentProxy = ui->tableViewContacts->currentIndex();
    int startProxy;
    if (currentProxy.isValid()) {
        startProxy = forward ? currentProxy.row() + 1 : currentProxy.row() - 1;
    } else {
        startProxy = forward ? 0 : rows - 1;
    }

    const int step = forward ? 1 : -1;
    for (int r = startProxy; r >= 0 && r < rows; r += step) {
        const QModelIndex proxyIdx = proxyModelContacts->index(r, 0);
        const QModelIndex srcIdx = proxyModelContacts->mapToSource(proxyIdx);
        if (contactRowMatches(srcIdx.row(), needleLower)) {
            ui->tableViewContacts->setCurrentIndex(proxyIdx);
            ui->tableViewContacts->scrollTo(proxyIdx, QAbstractItemView::PositionAtCenter);
            return true;
        }
    }
    return false;
}

void MainWindow::ExportContactsXML()
{
    const QDomDocument document = OrganizerImportExport::contactsDocument(m_contactController->contactSnapshots());
    const QString filename = QFileDialog::getSaveFileName(this, QStringLiteral("Save Contacts Xml"), QStringLiteral("."), QStringLiteral("Xml files (*.xml)"));
    OrganizerImportExport::saveXmlDocument(filename, document);
}

void MainWindow::ImportContactsXML()
{
    QDomDocument document;
    const QString filename = QFileDialog::getOpenFileName(this, QStringLiteral("Open Contacts Xml"), QStringLiteral("."), QStringLiteral("Xml files (*.xml)"));
    if (!OrganizerImportExport::loadXmlDocument(filename, &document)) {
        return;
    }

    bool selected = false;
    const QString collectionId = chooseWritableCollection(CollectionKind::AddressBook, tr("Import contacts to:"), &selected);
    if (!selected) {
        return;
    }
    const QList<ContactSnapshot> importedContacts = OrganizerImportExport::contactsFromDocument(document);
    watchFuture(this, m_contactController->importContactsAsync(importedContacts, collectionId), [this](const ImportResult &result) {
        if (result.failed > 0) {
            QMessageBox::warning(this, tr("Organizer"),
                                 importFailureMessage(tr("contacts"), result.failed, result.firstFailureStatus));
        }
        refreshContactsView();
    });

}

void MainWindow::ExportAppointmentsXML()
{
    const QDomDocument document = OrganizerImportExport::appointmentsDocument(m_appointmentReader.calendarObjectSummaries(),
                                                                              static_cast<int>(locale.firstDayOfWeek()));

    const QString filename = QFileDialog::getSaveFileName(this, QStringLiteral("Save Appointments Xml"), QStringLiteral("."), QStringLiteral("Xml files (*.xml)"));
    OrganizerImportExport::saveXmlDocument(filename, document);

}

void MainWindow::ImportAppointmentsXML()
{
    QDomDocument document;
    const QString filename = QFileDialog::getOpenFileName(this, QStringLiteral("Open Appointments Xml"), QStringLiteral("."), QStringLiteral("Xml files (*.xml)"));
    if (!OrganizerImportExport::loadXmlDocument(filename, &document)) {
        return;
    }

    bool selected = false;
    const QString collectionId = chooseWritableCollection(CollectionKind::Calendar, tr("Import appointments to:"), &selected);
    if (!selected) {
        return;
    }

    const QList<AppointmentImportData> importedAppointments =
            OrganizerImportExport::appointmentsFromDocument(document, static_cast<int>(locale.firstDayOfWeek()));
    watchFuture(this,
                m_calendarController->addImportedAppointmentsAsync(importedAppointments, collectionId),
                [this](const ImportResult &importResult) {
        if (importResult.failed > 0) {
            QMessageBox::warning(this, tr("Organizer"),
                                 importFailureMessage(tr("appointments"),
                                                      importResult.failed,
                                                      importResult.firstFailureStatus));
        }
        refreshCalendarView();
    });
}




void MainWindow::on_actionExit_triggered()
{
    QApplication::quit();
}

void MainWindow::on_actionNew_Window_triggered()
{
    if (auto *application = qobject_cast<LXQtOrganizerApplication *>(QApplication::instance())) {
        application->newWindow();
        return;
    }

    static OrganizerApplicationContext fallbackContext;
    MainWindow *window = new MainWindow(fallbackContext);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
}

void MainWindow::on_actionClose_Window_triggered()
{
    close();
}


void MainWindow::on_actionNew_Appointment_triggered()
{
    NewAppointment();
}

void MainWindow::on_actionNew_Task_triggered()
{
    NewTask();
}

void MainWindow::on_listViewDay_doubleClicked(const QModelIndex &index)
{
    Q_UNUSED(index)
    const TaskSnapshot task = selectedTaskSnapshot();
    if (task.todo.isNull()) {
        return;
    }
    EditTask(task);
}
void MainWindow::on_actionUpcoming_Schedule_triggered()
{
    checkAppointmentsNextSevenDays();
}

void MainWindow::on_actionNew_Contact_triggered()
{
    NewContact();
}

void MainWindow::on_actionDelete_triggered()
{
    if (ui->tabWidget->currentWidget() == ui->tabCalendar) {
        deleteSelectedCalendarItem();
        return;
    }

    if (ui->tabWidget->currentWidget() == ui->tabContacts) {
        bool hasSelection = false;
        const ContactSnapshot contact = selectedContactFromView(tr("Select a contact to delete."), &hasSelection);
        if (!hasSelection) {
            return;
        }

        if (contact.addressee().isEmpty()) {
            QMessageBox::warning(this, tr("Organizer"), tr("Could not load contact."));
            refreshContactsView();
            return;
        }
        if (!m_collectionService.isAddressBookWritable(contact.storage.collectionId)) {
            QMessageBox::warning(this, tr("Organizer"), tr("This contact belongs to a read-only or unavailable collection."));
            refreshContactsView();
            return;
        }

        QString name = QStringLiteral("%1 %2")
                .arg(contact.addressee().givenName(), contact.addressee().familyName())
                .simplified();
        if (name.isEmpty()) {
            name = contact.addressee().preferredEmail();
        }
        if (name.isEmpty()) {
            name = tr("selected contact");
        }
        const int answer = QMessageBox::warning(this,
                                                tr("Organizer"),
                                                tr("Delete contact \"%1\"?").arg(name),
                                                QMessageBox::Yes | QMessageBox::No,
                                                QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }

        watchFuture(this, m_contactController->removeContactAsync(contact), [this](StorageStatus deleteStatus) {
            if (!operationSucceeded(deleteStatus)) {
                QMessageBox::warning(this, tr("Organizer"),
                                     operationFailureMessage(tr("delete"), tr("contact"), deleteStatus));
                refreshContactsView();
                return;
            }
            refreshContactsView();
            selectedContact = ContactSnapshot();
        });
        return;
    }
}

void MainWindow::on_actionCut_triggered()
{
    if (ui->tabWidget->currentWidget() == ui->tabCalendar) {
        copySelectedAppointmentToClipboard(true);
    }
}

void MainWindow::on_actionCopy_triggered()
{
    if (ui->tabWidget->currentWidget() == ui->tabCalendar) {
        copySelectedAppointmentToClipboard(false);
    }
}

void MainWindow::on_actionPaste_triggered()
{
    if (ui->tabWidget->currentWidget() == ui->tabCalendar) {
        pasteAppointmentFromClipboard(selectedDate);
    }
}

void MainWindow::on_actionFind_triggered()
{
    showCurrentFindBar();
}

void MainWindow::on_actionAbout_triggered()
{
    QDialog dialog(this);
    Ui::AboutDialog aboutUi;
    aboutUi.setupUi(&dialog);
    dialog.setWindowIcon(QIcon::fromTheme(QStringLiteral("help-about")));
    dialog.setWindowModality(Qt::WindowModal);

    const QIcon appIcon = QIcon::fromTheme(QStringLiteral("lxqt-organizer"));
    aboutUi.iconLabel->setPixmap(appIcon.pixmap(64, 64));
    aboutUi.titleLabel->setText(QStringLiteral("<center><span style='font-size:16pt; font-weight:600;'>LXQt Organizer %1</span></center>")
                                .arg(QStringLiteral(LXQT_ORGANIZER_VERSION)));
    aboutUi.summaryLabel->setText(tr("Lightweight personal information manager"));
    aboutUi.linksLabel->setText(QStringLiteral("<center><a href='https://github.com/lxqt/organizer'>https://github.com/lxqt/organizer</a><br>")
                                + tr("LXQt Project: ")
                                + QStringLiteral("<a href='https://lxqt-project.org'>https://lxqt-project.org</a></center>"));

    auto setTextTab = [](QTextBrowser *browser, const QString &text) {
        browser->setOpenExternalLinks(true);
        browser->setFrameShape(QFrame::NoFrame);
        browser->setHtml(text);
    };

    setTextTab(aboutUi.aboutBrowser,
               QStringLiteral("<center>")
                   + tr("LXQt Organizer is a Qt lightweight personal information" " manager developed by Alan Crispin").toHtmlEscaped()
                   + QStringLiteral("<br><br>")
                   + tr("Built with Qt and LXQt libraries.")
                   + QStringLiteral("</center>"));
    setTextTab(aboutUi.authorsBrowser,
               QStringLiteral("<b>") + tr("Programming:") + QStringLiteral("</b><br>")
                   + QStringLiteral("<a href='mailto:crispinalan@gmail.com'>Alan Crispin</a><br><br>")
                   + QStringLiteral("<b>") + tr("Maintained by:") + QStringLiteral("</b><br>")
                   + QStringLiteral("<a href='https://lxqt-project.org'>LXQt Project</a>"));
    setTextTab(aboutUi.licenseBrowser,
               QStringLiteral("<p><i>LXQt Organizer</i> ")
                   + tr("is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License, version 2 or later.")
                   + QStringLiteral("</p><p>")
                   + tr("It is distributed in the hope that it will be useful, but without any warranty.")
                   + QStringLiteral("</p>"));

    connect(aboutUi.buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    dialog.exec();
}

void MainWindow::on_tableViewContacts_clicked(const QModelIndex &index)
{
    Q_UNUSED(index)
    selectedContact = selectedContactFromView();
    updateStatusItemCount();
}

void MainWindow::on_actionMail_To_triggered()
{
    bool hasSelection = false;
    const ContactSnapshot contact = selectedContactFromView(tr("Select a contact to email."), &hasSelection);
    if (!hasSelection) {
        return;
    }

    const QString email = contact.addressee().preferredEmail().trimmed();
    if (email.isEmpty()) {
        QMessageBox::information(this, tr("Organizer"), tr("The selected contact does not have an email address."));
        return;
    }

    QUrl url;
    url.setScheme(QStringLiteral("mailto"));
    url.setPath(email);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("subject"), tr("Enter the subject"));
    query.addQueryItem(QStringLiteral("body"), tr("Enter message"));
    url.setQuery(query);

    if (!QDesktopServices::openUrl(url)) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not open the default mail application."));
    }
}

void MainWindow::on_actionQuick_Full_View_triggered()
{
    if (ui->tabWidget->currentWidget() == ui->tabContacts) {
        flagQuickView = !flagQuickView;
        setContactDetailsVisible(flagQuickView);
    } else {
        flagDayListVisible = !flagDayListVisible;
        ui->appointmentsPane->setVisible(flagDayListVisible);
        updateFindBarVisibility();
        saveSettings();
    }
    updateViewToggleAction();
}

void MainWindow::on_tableViewContacts_doubleClicked(const QModelIndex &index)
{
    Q_UNUSED(index)
    bool hasSelection = false;
    const ContactSnapshot contact = selectedContactFromView(&hasSelection);
    if (!hasSelection) {
        return;
    }

    UpdateContact(contact);
}

void MainWindow::on_actionNext_Month_triggered()
{
    gotoNextMonth();
}

void MainWindow::on_actionPrevious_Month_triggered()
{
    gotoPreviousMonth();
}

void MainWindow::on_actionToday_triggered()
{
    gotoToday();
}

void MainWindow::on_actionCheck_For_Birthdays_triggered()
{
    checkForBirthdaysNextSevenDays();
}

void MainWindow::on_actionShow_Birthdays_triggered()
{
    flagShowBirthdays = ui->actionShow_Birthdays->isChecked();
    refreshCalendarView();
}

void MainWindow::on_actionShow_Holidays_triggered()
{
    flagShowHolidays = ui->actionShow_Holidays->isChecked();
    refreshCalendarView();
}



void MainWindow::on_actionExport_Appointments_triggered()
{
    ExportAppointmentsXML();
}

void MainWindow::on_actionImport_Appointments_triggered()
{
    ImportAppointmentsXML();
}

void MainWindow::on_actionExport_Contacts_triggered()
{
    ExportContactsXML();
}

void MainWindow::on_actionImport_Contacts_triggered()
{
    ImportContactsXML();
}


void MainWindow::on_actionPreferences_triggered()
{
    SetPreferences();
}

void MainWindow::createAppointmentFromTray()
{
    NewAppointment();
}

void MainWindow::createTaskFromTray()
{
    NewTask();
}

void MainWindow::showUpcomingScheduleFromTray()
{
    checkAppointmentsNextSevenDays();
}

void MainWindow::showPreferencesFromTray()
{
    SetPreferences();
}

void MainWindow::on_actionAccounts_triggered()
{
    SetAccounts();
}

void MainWindow::on_actionRefresh_triggered()
{
    if (!m_applicationContext.reloadCollections()) {
        QMessageBox::warning(this, tr("Organizer"), tr("Could not refresh accounts."));
    }

    refreshCollectionViews();
}

PrintRequest MainWindow::makePrintRequest(const PrintOptions &options)
{
    PrintRequest request;
    request.options = options;
    request.locale = locale;
    request.mondayFirst = locale.firstDayOfWeek() == Qt::Monday;

    const QPair<QDate, QDate> range = PrintRenderer::dateRange(options);
    const QList<AppointmentOccurrence> appointments = m_appointmentReader.appointmentOccurrencesInDateRange(range.first, range.second);
    for (const AppointmentOccurrence &occurrence : appointments) {
        if (isCalendarCollectionVisible(occurrence.ref.storage.collectionId)) {
            request.appointments.append(occurrence);
        }
    }

    const QList<TaskSnapshot> tasks = m_taskController->taskSnapshots();
    for (const TaskSnapshot &snapshot : tasks) {
        if (isCalendarCollectionVisible(snapshot.storage.collectionId)) {
            request.tasks.append(snapshot);
        }
    }

    return request;
}

PrintListingRequest MainWindow::makeContactsPrintRequest()
{
    QList<ContactSnapshot> contacts = contactList;
    if (contacts.isEmpty()) {
        contacts = m_contactController->contactSnapshots();
    }
    return ReportBuilder::contactsPrintRequest(contacts,
                                               hiddenContactCollectionIds,
                                               m_collectionService.addressBookList(),
                                               locale,
                                               tr("Contacts"));
}

void MainWindow::printListingReport(PrintListingRequest request, PrintDialog::OutputMode defaultOutputMode)
{
    PrintOutput::runListing(this, request, defaultOutputMode, tr("Print"));
}

void MainWindow::printCalendar(PrintDialog::OutputMode defaultOutputMode)
{
    PrintDialog dialog(selectedDate, defaultOutputMode, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const PrintOptions options = dialog.printOptions();
    const PrintRequest request = makePrintRequest(options);

    PrintOutput::run(this,
                     {dialog.outputMode(), options.paperSize, QStringLiteral("cal.pdf"), dialog.fileName(), tr("Print")},
                     [request](const QString &fileName) {
                         return PrintRenderer::renderPdfFile(fileName, request);
                     },
                     [request](QPagedPaintDevice *device) {
                         return PrintRenderer::render(device, request);
                     },
                     [request](QPagedPaintDevice *device) {
                         return PrintRenderer::render(device, request);
                     });
}

void MainWindow::printCurrentView(PrintDialog::OutputMode defaultOutputMode)
{
    if (ui->tabWidget->currentWidget() == ui->tabContacts) {
        printListingReport(makeContactsPrintRequest(), defaultOutputMode);
        return;
    }

    printCalendar(defaultOutputMode);
}

void MainWindow::on_actionPrint_triggered()
{
    printCurrentView(PrintDialog::OutputMode::Print);
}

void MainWindow::on_actionIncrease_Font_triggered()
{
    increaseFont();
}

void MainWindow::on_actionDecrease_Font_triggered()
{
    decreaseFont();
}

void MainWindow::on_actionReset_Font_triggered()
{
    resetFont();
}

void MainWindow::on_actionSide_Panel_triggered(bool checked)
{
    setSidePanelVisible(checked);
}

void MainWindow::loadSettings()
{
    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));

    settings.beginGroup(QStringLiteral("CoreSettings"));
    currentPreferences.m_playAudio = settings.value(QStringLiteral("PlayAudio"), playAudio).toInt();
    currentPreferences.m_applicationFontSize = settings.value(QStringLiteral("ApplicationFontSize"), applicationFontSize).toInt();
    currentPreferences.m_defaultEarlyWarningDays = settings.value(QStringLiteral("DefaultEarlyWarningDays"), currentPreferences.m_defaultEarlyWarningDays).toInt();
    currentPreferences.m_defaultAlarmMinutes = alarmMinutesFromList(settings.value(QStringLiteral("DefaultAlarmMinutes"),
                                                                                   alarmMinutesToList(currentPreferences.m_defaultAlarmMinutes)).toStringList(),
                                                                    currentPreferences.m_defaultAlarmMinutes);
    currentPreferences.m_dayViewTimeStart = qBound(0,
                                                   settings.value(QStringLiteral("DayviewTimeStart"),
                                                                  currentPreferences.m_dayViewTimeStart).toInt(),
                                                   23);
    currentPreferences.m_dayViewTimeFinish = qBound(currentPreferences.m_dayViewTimeStart + 1,
                                                    settings.value(QStringLiteral("DayviewTimeFinish"),
                                                                   currentPreferences.m_dayViewTimeFinish).toInt(),
                                                    24);
    currentPreferences.m_keepRunningInTray = settings.value(QStringLiteral("KeepRunningInTray"),
                                                            currentPreferences.m_keepRunningInTray).toBool();
    const bool sidePanelVisible = settings.value(QStringLiteral("SidePanelVisible"), true).toBool();
    flagDayListVisible = settings.value(QStringLiteral("AppointmentsPaneVisible"), flagDayListVisible).toBool();
    sidePanelSplitterState = settings.value(QStringLiteral("SidePanelSplitterState")).toByteArray();
    calendarSplitterState = settings.value(QStringLiteral("CalendarSplitterState")).toByteArray();
    hiddenCalendarCollectionIds = stringSetFromList(settings.value(QStringLiteral("HiddenCalendarCollections")).toStringList());
    hiddenContactCollectionIds = stringSetFromList(settings.value(QStringLiteral("HiddenContactCollections")).toStringList());
    settings.endGroup();
    ui->sidePanel->setVisible(sidePanelVisible);
    ui->actionSide_Panel->setChecked(sidePanelVisible);
    //qDebug()<<"Settings loaded";
}

void MainWindow::saveSettings()
{
    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    settings.beginGroup(QStringLiteral("CoreSettings"));
    settings.setValue(QStringLiteral("PlayAudio"),currentPreferences.m_playAudio);
    settings.setValue(QStringLiteral("ApplicationFontSize"),currentPreferences.m_applicationFontSize);
    settings.setValue(QStringLiteral("DefaultEarlyWarningDays"), currentPreferences.m_defaultEarlyWarningDays);
    settings.setValue(QStringLiteral("DefaultAlarmMinutes"), alarmMinutesToList(currentPreferences.m_defaultAlarmMinutes));
    settings.setValue(QStringLiteral("DayviewTimeStart"), currentPreferences.m_dayViewTimeStart);
    settings.setValue(QStringLiteral("DayviewTimeFinish"), currentPreferences.m_dayViewTimeFinish);
    settings.setValue(QStringLiteral("KeepRunningInTray"), currentPreferences.m_keepRunningInTray);
    settings.setValue(QStringLiteral("SidePanelVisible"), ui->sidePanel->isVisible());
    settings.setValue(QStringLiteral("AppointmentsPaneVisible"), ui->appointmentsPane->isVisible());
    settings.setValue(QStringLiteral("SidePanelSplitterState"), ui->splitter->saveState());
    settings.setValue(QStringLiteral("CalendarSplitterState"), ui->calendarSplitter->saveState());
    settings.setValue(QStringLiteral("HiddenCalendarCollections"), QStringList(hiddenCalendarCollectionIds.values()));
    settings.setValue(QStringLiteral("HiddenContactCollections"), QStringList(hiddenContactCollectionIds.values()));
    settings.endGroup();
    //qDebug()<<"Settings saved";
}
