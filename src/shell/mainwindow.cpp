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
#include "ui_mainwindow.h"

#include "daytimelinewidget.h"
#include "preferencesdialog.h"
#include "monthcalendarwidget.h"
#include "applicationcontext.h"
#include "calendarpane.h"
#include "calendarpanecontroller.h"
#include "contactspane.h"
#include "contactspanecontroller.h"
#include "actionrouter.h"
#include "statusbarpresenter.h"
#include "windowsettingsstore.h"
#include "tasklistmodel.h"

#include <LXQt/Settings>

#include <QPainter>
#include <QApplication>
#include <QCloseEvent>
#include <QFile>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QSplitter>
#include <QTextBrowser>
#include <QTimer>
#include <QTableView>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

MainWindow::MainWindow(ApplicationContext &context, FontSizeController &fontSizeController, QWidget *parent)
    : QMainWindow(parent)
    , m_applicationContext(context)
    , m_collectionService(context.collectionService())
    , m_eventReader(context.eventReader())
    , m_eventService(context.eventService())
    , m_taskService(context.taskService())
    , m_contactService(context.contactService())
    , m_fontSizeController(&fontSizeController)
    , m_ui(new Ui::MainWindow)
{
    m_ui->setupUi(this);
    composeWindow();
}

ApplicationContext &MainWindow::applicationContext()
{
    return m_applicationContext;
}

const CollectionService &MainWindow::collectionService() const
{
    return m_collectionService;
}

const EventReader &MainWindow::eventReader() const
{
    return m_eventReader;
}

const EventService &MainWindow::eventService() const
{
    return m_eventService;
}

const TaskService &MainWindow::taskService() const
{
    return m_taskService;
}

const ContactService &MainWindow::contactService() const
{
    return m_contactService;
}

PreferencesController *MainWindow::preferencesController() const
{
    return m_preferencesController.get();
}

ReloadCoordinator *MainWindow::dataReloadCoordinator() const
{
    return m_reloadCoordinator.get();
}

MainWindow::~MainWindow()
{
    delete m_ui;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == m_calendarPane->dayTimeline() || watched == m_calendarPane->listViewDay() ||
         watched == m_calendarPane->tableWidgetCalendar()) &&
        event->type() == QEvent::KeyPress && handleCalendarKeyPress(static_cast<QKeyEvent *>(event)))
    {
        return true;
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QMainWindow::closeEvent(event);
}

void MainWindow::reloadCalendarData()
{
    const QDate date = selectedCalendarDate();
    setSelectedCalendarDate(date);

    if (m_calendarPane)
    {
        m_calendarPane->setSelectedDate(date);
    }
    if (m_reloadCoordinator)
    {
        m_reloadCoordinator->setCalendarWindow(QDate(date.year(), date.month(), 1),
                                               QDate(date.year(), date.month(), 1).addMonths(1).addDays(-1),
                                               QDate::currentDate());
        m_reloadCoordinator->reloadCalendar();
    }
}

void MainWindow::refreshCalendarView()
{
    reloadCalendarData();
    updateStatusSelectedDate();
}

void MainWindow::refreshContactsView()
{
    m_reloadCoordinator->reloadContacts();
}

void MainWindow::refreshCollectionViews()
{
    refreshContactsView();
    refreshCalendarView();
    updateCollectionActionState();
}

QDate MainWindow::selectedCalendarDate() const
{
    return m_calendarPane && m_calendarPane->selectedDate().isValid() ? m_calendarPane->selectedDate()
                                                                      : QDate::currentDate();
}

QLocale MainWindow::currentLocale() const
{
    return m_preferencesController ? m_preferencesController->locale() : QLocale::system();
}

bool MainWindow::contactCollectionVisible(const QString &collectionId) const
{
    return !m_contactsPane || m_contactsPane->visibility().isVisible(collectionId);
}

QList<ContactSnapshot> MainWindow::visibleContacts() const
{
    return m_contactsPane ? m_contactsPane->contacts() : QList<ContactSnapshot>();
}

QDate MainWindow::selectedDate() const
{
    return selectedCalendarDate();
}

void MainWindow::calendarDataChanged()
{
    refreshCalendarView();
}

void MainWindow::contactsDataChanged()
{
    refreshContactsView();
}

void MainWindow::setSelectedCalendarDate(const QDate &date)
{
    if (!date.isValid())
    {
        return;
    }
    if (m_calendarPane)
    {
        m_calendarPane->setSelectedDate(date);
    }
}

void MainWindow::setApplicationFontSize(int fontsize)
{
    if (!m_fontSizeController)
    {
        return;
    }
    m_fontSizeController->setFontSize(fontsize);
    m_fontSizeController->applyCalendarFont(m_calendarPane->tableWidgetCalendar());
}

void MainWindow::setPreferences()
{
    Preferences preferences = m_preferencesController ? m_preferencesController->preferences() : Preferences();
    PreferencesDialog preferencesDialog(this, &preferences);
    preferencesDialog.setModal(true);


    if (preferencesDialog.exec() == QDialog::Accepted)
    {
        preferences = preferencesDialog.preferences();

        setWindowTitle(tr("LXQt Organizer"));
        setApplicationFontSize(preferences.applicationFontSize);
        refreshCalendarView();
        if (m_preferencesController)
        {
            m_preferencesController->setPreferences(preferences);
        }
        saveSettings();
    }
    if (m_preferencesController)
    {
        setApplicationFontSize(m_preferencesController->preferences().applicationFontSize);
    }
}

void MainWindow::increaseFont()
{
    if (m_preferencesController)
    {
        const int fontSize = qMin(m_preferencesController->preferences().applicationFontSize + 1, 36);
        m_preferencesController->updateApplicationFontSize(fontSize);
    }
}

void MainWindow::decreaseFont()
{
    if (m_preferencesController)
    {
        const int fontSize = qMax(m_preferencesController->preferences().applicationFontSize - 1, 8);
        m_preferencesController->updateApplicationFontSize(fontSize);
    }
}

void MainWindow::resetFont()
{
    if (m_preferencesController)
    {
        m_preferencesController->updateApplicationFontSize(18);
    }
}

CollectionSelection MainWindow::writableCollectionSelection(CollectionKind kind,
                                                            const QString &currentCollectionId) const
{
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    return CollectionPicker::writableCollectionSelection(*catalog, kind, currentCollectionId);
}

CollectionSummary MainWindow::collectionSummary(CollectionKind kind, const QString &collectionId) const
{
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    const QList<Collection> collections =
        kind == CollectionKind::Calendar ? catalog->calendarList() : catalog->addressBookList();
    for (const Collection &candidate : collections)
    {
        if (candidate.id == collectionId)
        {
            return {candidate.id, candidate.displayName, candidate.color};
        }
    }
    return {collectionId, collectionId, {}};
}

void MainWindow::updateCollectionActionState()
{
    bool hasWritableCalendar = false;
    const std::shared_ptr<const CollectionCatalog> catalog = m_applicationContext.catalog();
    for (const Collection &collection : catalog->calendarList())
    {
        if (collection.isWritable())
        {
            hasWritableCalendar = true;
            break;
        }
    }

    bool hasWritableAddressBook = false;
    for (const Collection &collection : catalog->addressBookList())
    {
        if (collection.isWritable())
        {
            hasWritableAddressBook = true;
            break;
        }
    }

    m_ui->actionNew_Event->setEnabled(hasWritableCalendar);
    m_ui->actionNew_Task->setEnabled(hasWritableCalendar);

    m_ui->actionNew_Contact->setEnabled(hasWritableAddressBook);
    updateActiveActionState();
    if (m_actionsController)
    {
        m_actionsController->refreshActionState();
    }
}

void MainWindow::updateActiveActionState()
{
    if (m_actionsController)
    {
        m_actionsController->refreshActionState();
    }
}

void MainWindow::updateStatusItemCount()
{
    if (m_statusPresenter)
    {
        m_statusPresenter->refresh();
    }
}

void MainWindow::updateStatusSelectedDate()
{
    if (m_statusPresenter)
    {
        m_statusPresenter->setSelectedDate(selectedCalendarDate(), currentLocale());
    }
}

bool MainWindow::handleCalendarKeyPress(QKeyEvent *event)
{
    if (!event || m_ui->tabWidget->currentWidget() != m_ui->tabCalendar)
    {
        return false;
    }

    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    if (modifiers == Qt::ControlModifier && key == Qt::Key_Up)
    {
        return m_calendarPane && m_calendarPane->selectAdjacentCalendarItem(-1);
    }
    if (modifiers == Qt::ControlModifier && key == Qt::Key_Down)
    {
        return m_calendarPane && m_calendarPane->selectAdjacentCalendarItem(1);
    }
    if (modifiers != Qt::NoModifier)
    {
        return false;
    }

    switch (key)
    {
    case Qt::Key_Escape:
        if (!m_calendarPane || !m_calendarPane->hasSelectedCalendarItem())
        {
            return false;
        }
        m_calendarPane->clearSelectedCalendarItem();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return m_calendarPane && m_calendarPane->editSelectedCalendarItem();
    case Qt::Key_Space:
        return m_calendarPane && m_calendarPane->toggleSelectedCalendarItemCompleted();
    case Qt::Key_Delete:
        return m_calendarPane && m_calendarPane->deleteSelectedCalendarItem();
    case Qt::Key_Left:
        return m_calendarPane && !m_calendarPane->hasSelectedCalendarItem() && m_calendarPane->moveSelectedDateBy(-1);
    case Qt::Key_Right:
        return m_calendarPane && !m_calendarPane->hasSelectedCalendarItem() && m_calendarPane->moveSelectedDateBy(1);
    case Qt::Key_Up:
        return m_calendarPane && !m_calendarPane->hasSelectedCalendarItem() && m_calendarPane->moveSelectedDateBy(-7);
    case Qt::Key_Down:
        return m_calendarPane && !m_calendarPane->hasSelectedCalendarItem() && m_calendarPane->moveSelectedDateBy(7);
    default:
        return false;
    }
}

void MainWindow::updateContactModel()
{
    if (m_preferencesController)
    {
        m_preferencesController->setQuickViewVisible(false);
    }
    m_ui->actionQuick_Full_View->setChecked(false);

    if (m_contactsPane)
    {
        m_contactsPane->setContactDetailsVisible(false);
    }
    updateViewToggleAction();
    updateStatusItemCount();
}

void MainWindow::setContactDetailsVisible(bool visible)
{
    if (m_contactsPane)
    {
        m_contactsPane->setContactDetailsVisible(visible);
    }
}

void MainWindow::updateViewToggleAction()
{
    if (m_ui->tabWidget->currentWidget() == m_ui->tabContacts)
    {
        const bool fallbackVisible = m_preferencesController && m_preferencesController->quickViewVisible();
        const bool detailsVisible = m_contactsPane ? m_contactsPane->contactDetailsVisible() : fallbackVisible;
        m_ui->actionQuick_Full_View->setChecked(detailsVisible);
        m_ui->actionQuick_Full_View->setText(tr("Full View"));
        m_ui->actionQuick_Full_View->setToolTip(detailsVisible ? tr("Show full contact view")
                                                               : tr("Show quick contact view"));
        return;
    }

    const bool eventsVisible = m_preferencesController && m_preferencesController->eventsPaneVisible();
    m_ui->actionQuick_Full_View->setChecked(eventsVisible);
    m_ui->actionQuick_Full_View->setText(tr("Tasks"));
    m_ui->actionQuick_Full_View->setToolTip(eventsVisible ? tr("Hide tasks") : tr("Show tasks"));
}

void MainWindow::on_actionExit_triggered()
{
    QApplication::quit();
}

void MainWindow::on_actionNew_Window_triggered()
{
    if (QMetaObject::invokeMethod(QApplication::instance(), "newWindow"))
    {
        return;
    }

    qFatal("LXQt Organizer application object does not provide newWindow()");
}

void MainWindow::on_actionClose_Window_triggered()
{
    close();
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
    aboutUi.titleLabel->setText(
        QStringLiteral("<center><span style='font-size:16pt; font-weight:600;'>LXQt Organizer %1</span></center>")
            .arg(QStringLiteral(LXQT_ORGANIZER_VERSION)));
    aboutUi.summaryLabel->setText(tr("Lightweight personal information manager"));
    aboutUi.linksLabel->setText(
        QStringLiteral(
            "<center><a href='https://github.com/lxqt/organizer'>https://github.com/lxqt/organizer</a><br>") +
        tr("LXQt Project: ") +
        QStringLiteral("<a href='https://lxqt-project.org'>https://lxqt-project.org</a></center>"));

    auto setTextTab = [](QTextBrowser *browser, const QString &text) {
        browser->setOpenExternalLinks(true);
        browser->setFrameShape(QFrame::NoFrame);
        browser->setHtml(text);
    };

    setTextTab(aboutUi.aboutBrowser,
               QStringLiteral("<center>") +
                   tr("LXQt Organizer is a Qt lightweight personal information"
                      " manager developed by Alan Crispin")
                       .toHtmlEscaped() +
                   QStringLiteral("<br><br>") + tr("Built with Qt and LXQt libraries.") + QStringLiteral("</center>"));
    setTextTab(aboutUi.authorsBrowser,
               QStringLiteral("<b>") + tr("Programming:") + QStringLiteral("</b><br>") +
                   QStringLiteral("<a href='mailto:crispinalan@gmail.com'>Alan Crispin</a><br><br>") +
                   QStringLiteral("<b>") + tr("Maintained by:") + QStringLiteral("</b><br>") +
                   QStringLiteral("<a href='https://lxqt-project.org'>LXQt Project</a>"));
    setTextTab(aboutUi.licenseBrowser,
               QStringLiteral("<p><i>LXQt Organizer</i> ") +
                   tr("is free software; you can redistribute it and/or modify it under the terms of the GNU General "
                      "Public License, version 2 or later.") +
                   QStringLiteral("</p><p>") +
                   tr("It is distributed in the hope that it will be useful, but without any warranty.") +
                   QStringLiteral("</p>"));

    connect(aboutUi.buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    dialog.exec();
}

void MainWindow::on_actionQuick_Full_View_triggered()
{
    if (m_ui->tabWidget->currentWidget() == m_ui->tabContacts)
    {
        const bool fallbackVisible = m_preferencesController && m_preferencesController->quickViewVisible();
        const bool visible = m_contactsPane ? !m_contactsPane->contactDetailsVisible() : !fallbackVisible;
        if (m_preferencesController)
        {
            m_preferencesController->setQuickViewVisible(visible);
        }
        setContactDetailsVisible(visible);
    }
    else
    {
        const bool visible = !(m_preferencesController && m_preferencesController->eventsPaneVisible());
        if (m_preferencesController)
        {
            m_preferencesController->setEventsPaneVisible(visible);
        }
        m_calendarPane->setEventsPaneVisible(visible);
        saveSettings();
    }
    updateViewToggleAction();
}

void MainWindow::on_actionNext_Month_triggered()
{
    if (m_calendarPane)
    {
        m_calendarPane->gotoNextMonth();
    }
}

void MainWindow::on_actionPrevious_Month_triggered()
{
    if (m_calendarPane)
    {
        m_calendarPane->gotoPreviousMonth();
    }
}

void MainWindow::on_actionToday_triggered()
{
    if (m_calendarPane)
    {
        m_calendarPane->gotoToday();
    }
}

void MainWindow::on_actionPreferences_triggered()
{
    setPreferences();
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

void MainWindow::loadSettings()
{
    const WindowSettingsStore::Snapshot snapshot = m_windowSettingsStore->load(m_preferencesController->preferences());
    if (m_preferencesController)
    {
        m_preferencesController->setPreferences(snapshot.preferences);
        m_preferencesController->setEventsPaneVisible(snapshot.eventsPaneVisible);
    }
    m_calendarSplitterState = snapshot.calendarSplitterState;
    if (m_calendarPane)
    {
        m_calendarPane->setEventsPaneVisible(m_preferencesController
                                                       ? m_preferencesController->eventsPaneVisible()
                                                       : snapshot.eventsPaneVisible);
    }
}

void MainWindow::saveSettings()
{
    WindowSettingsStore::Snapshot snapshot;
    snapshot.preferences = m_preferencesController ? m_preferencesController->preferences() : Preferences();
    snapshot.eventsPaneVisible = m_calendarPane->eventsPane()->isVisible();
    snapshot.calendarSplitterState = m_calendarPane->calendarSplitter()->saveState();
    m_windowSettingsStore->save(snapshot);
}
