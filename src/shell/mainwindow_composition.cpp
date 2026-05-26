#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "calendarpane.h"
#include "calendarpanecontroller.h"
#include "contactspane.h"
#include "contactspanecontroller.h"
#include "daytimelinewidget.h"
#include "actionrouter.h"
#include "statusbarpresenter.h"
#include "monthcalendarwidget.h"
#include "applicationcontext.h"
#include "tasklistmodel.h"
#include "windowsettingsstore.h"

#include <QApplication>
#include <QIcon>
#include <QKeySequence>
#include <QMessageBox>
#include <QSplitter>
#include <QTableView>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

class MainWindowComposer
{
public:
    MainWindowComposer(MainWindow &window,
                       Ui::MainWindow &ui,
                       ApplicationContext &applicationContext,
                       FontSizeController &fontSizeController)
        : w(window)
        , ui(ui)
        , context(applicationContext)
        , fontSizeController(fontSizeController)
    {}

    void compose()
    {
        createCoordinators();
        configurePanes();
        wirePaneSignals();
        wirePreferenceSignals();
        buildCentralLayout();
        setupShellActions();
        setupToolbar();
        setupControllers();
        setupStatusPresenter();
        loadStorageAndSettings();
        setupInitialCalendarState();
    }

private:
    void createCoordinators()
    {
        w.m_windowSettingsStore = std::make_unique<WindowSettingsStore>(&w);
        w.m_preferencesController = std::make_unique<PreferencesController>(&w);
        w.m_reloadCoordinator =
            std::make_unique<ReloadCoordinator>(w.m_eventReader, w.m_taskService, w.m_contactService, &w);
    }

    void configurePanes()
    {
        w.m_calendarPane = ui.tabCalendar;
        CalendarPane::Deps calendarDeps;
        calendarDeps.eventService = &w.m_eventService;
        calendarDeps.taskService = &w.m_taskService;
        calendarDeps.eventReader = &w.m_eventReader;
        calendarDeps.collectionService = &w.m_collectionService;
        calendarDeps.reloads = w.m_reloadCoordinator.get();
        calendarDeps.preferences = w.m_preferencesController.get();
        calendarDeps.context = &w;
        w.m_calendarPane->configure(calendarDeps);
        w.m_calendarPaneController = std::make_unique<CalendarPaneController>(w.m_calendarPane, calendarDeps, &w);

        w.m_contactsPane = ui.tabContacts;
        ContactsPane::Deps contactsDeps;
        contactsDeps.contactService = &w.m_contactService;
        contactsDeps.collectionService = &w.m_collectionService;
        contactsDeps.reloads = w.m_reloadCoordinator.get();
        contactsDeps.preferences = w.m_preferencesController.get();
        contactsDeps.context = &w;
        w.m_contactsPane->configure(contactsDeps);
        w.m_contactsPaneController = std::make_unique<ContactsPaneController>(w.m_contactsPane, contactsDeps, &w);
    }

    void wirePaneSignals()
    {
        QObject::connect(w.m_calendarPane, &CalendarPane::selectionChanged, &w, [&window = w]() {
            window.updateActiveActionState();
            window.updateStatusItemCount();
        });
        QObject::connect(w.m_calendarPane, &CalendarPane::itemCountChanged, &w, &MainWindow::updateStatusItemCount);
        QObject::connect(w.m_contactsPane, &ContactsPane::selectionChanged, &w, [&window = w]() {
            window.updateStatusItemCount();
            window.updateCollectionActionState();
        });
        QObject::connect(w.m_contactsPane, &ContactsPane::itemCountChanged, &w, &MainWindow::updateStatusItemCount);
    }

    void wirePreferenceSignals()
    {
        QObject::connect(w.m_preferencesController.get(),
                         &PreferencesController::dayViewRangeChanged,
                         &w,
                         [&w = w](int startHour, int finishHour) {
                             w.m_calendarPane->dayTimeline()->setDayViewTimeRange(startHour, finishHour);
                         });
        QObject::connect(w.m_preferencesController.get(),
                         &PreferencesController::applicationFontSizeChanged,
                         &w,
                         [&w = w](int fontSize) {
                             if (w.m_fontSizeController)
                             {
                                 w.m_fontSizeController->setFontSize(fontSize);
                                 w.m_fontSizeController->applyCalendarFont(w.m_calendarPane->tableWidgetCalendar());
                             }
                         });
        QObject::connect(&fontSizeController, &FontSizeController::fontSizeChanged, &w, [&w = w](int fontSize) {
            if (w.m_preferencesController)
            {
                Preferences preferences = w.m_preferencesController->preferences();
                preferences.applicationFontSize = fontSize;
                w.m_preferencesController->setPreferences(preferences);
            }
        });
    }

    void buildCentralLayout()
    {
        w.centralWidget()->layout()->setContentsMargins(0, 0, 0, 0);
        QWidget *mainPane = new QWidget;
        QVBoxLayout *mainPaneLayout = new QVBoxLayout(mainPane);
        mainPaneLayout->setContentsMargins(0, 0, 0, 0);
        mainPaneLayout->setSpacing(0);
        w.m_calendarPane->gridLayout()->removeWidget(w.m_calendarPane->eventFindBar());
        ui.gridLayout_2->removeWidget(ui.tabWidget);
        ui.tabWidget->setParent(mainPane);
        mainPaneLayout->addWidget(ui.tabWidget);
        w.m_calendarPane->eventFindBar()->setParent(mainPane);
        mainPaneLayout->addWidget(w.m_calendarPane->eventFindBar());
        w.m_calendarPane->eventFindBar()->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        ui.gridLayout_2->addWidget(mainPane, 0, 0);
        ui.mainToolBar->setFloatable(false);
        ui.mainToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
        ui.tabWidget->setDocumentMode(true);
        QObject::connect(w.m_calendarPane->calendarSplitter(),
                         &QSplitter::splitterMoved,
                         &w,
                         [&window = w]() { window.saveSettings(); });
        QObject::connect(ui.tabWidget, &QTabWidget::currentChanged, &w, [&window = w, &uiRef = ui]() {
            if (window.m_actionsController)
            {
                auto *active = dynamic_cast<IActivePane *>(uiRef.tabWidget->currentWidget());
                window.m_actionsController->setActivePane(active);
                if (window.m_statusPresenter)
                {
                    window.m_statusPresenter->setActivePane(active);
                }
            }
            window.updateViewToggleAction();
            window.m_calendarPane->eventFindStatusLabel()->clear();
            window.updateStatusItemCount();
            window.updateActiveActionState();
        });
    }

    void setupShellActions()
    {
        w.setWindowTitle(MainWindow::tr("LXQt Organizer"));
        w.setWindowIcon(QIcon::fromTheme(QStringLiteral("lxqt-organizer")));
        ui.actionClose_Window->setShortcut(QKeySequence::Close);
        ui.actionNew_Event->setIconText(MainWindow::tr("New"));
        ui.actionNew_Task->setIconText(MainWindow::tr("Task"));
        ui.actionExit->setShortcut(QKeySequence::Quit);
        ui.actionNew_Event->setShortcut(QKeySequence::New);
        ui.actionNew_Task->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N));
        ui.actionNew_Contact->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
        ui.actionDelete->setShortcut(QKeySequence::Delete);
        ui.actionFind->setShortcut(QKeySequence::Find);
        ui.actionFind_Next->setShortcut(QKeySequence::FindNext);
        ui.actionFind_Previous->setShortcut(QKeySequence::FindPrevious);
        ui.actionToday->setIconText(MainWindow::tr("Today"));
        ui.actionToday->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
        ui.actionPrevious_Month->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
        ui.actionNext_Month->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
        ui.actionPreferences->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
        ui.actionIncrease_Font->setShortcuts(QKeySequence::ZoomIn);
        ui.actionDecrease_Font->setShortcuts(QKeySequence::ZoomOut);
        ui.actionReset_Font->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
        ui.actionQuick_Full_View->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
        ui.actionQuick_Full_View->setCheckable(true);
    }

    void setupToolbar()
    {
        if (QToolButton *todayButton = qobject_cast<QToolButton *>(ui.mainToolBar->widgetForAction(ui.actionToday)))
        {
            todayButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            todayButton->setText(ui.actionToday->iconText());
        }
        if (QToolButton *newButton =
                qobject_cast<QToolButton *>(ui.mainToolBar->widgetForAction(ui.actionNew_Event)))
        {
            newButton->setMenu(ui.menuNew);
            newButton->setPopupMode(QToolButton::MenuButtonPopup);
            newButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            newButton->setText(ui.actionNew_Event->iconText());
            newButton->setToolTip(MainWindow::tr("Create an event. Use the menu for tasks and contacts."));
        }
        if (QToolButton *quickFullButton =
                qobject_cast<QToolButton *>(ui.mainToolBar->widgetForAction(ui.actionQuick_Full_View)))
        {
            quickFullButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
        }
    }

    void setupControllers()
    {
        w.m_actionsController = std::make_unique<ActionRouter>(&ui, &w);
        w.m_actionsController->setCommandPanes(w.m_calendarPane, w.m_contactsPane);
        w.m_actionsController->setActivePane(w.m_calendarPane);
    }

    void setupStatusPresenter()
    {
        w.m_statusPresenter = std::make_unique<StatusBarPresenter>(ui.statusBar, ui.itemCountLabel, &w);
        w.m_statusPresenter->setLocaleProvider([&window = w]() { return window.currentLocale(); });
        w.m_statusPresenter->setActivePane(w.m_calendarPane);
        QObject::connect(w.m_reloadCoordinator.get(),
                         &ReloadCoordinator::readFailures,
                         w.m_statusPresenter.get(),
                         &StatusBarPresenter::showReadFailures);
        w.updateStatusSelectedDate();
        w.updateViewToggleAction();
    }

    void loadStorageAndSettings()
    {
        if (!context.reloadCollections())
        {
            QMessageBox::warning(
                &w, MainWindow::tr("Organizer"), MainWindow::tr("Could not initialize calendar and contact storage."));
        }
        w.m_calendarPane->dayTimeline()->setCollectionSummaryProvider(
            [&window = w](const QString &collectionId) {
                return window.collectionSummary(CollectionKind::Calendar, collectionId);
            });
        w.loadSettings();
        w.setApplicationFontSize(w.m_preferencesController->preferences().applicationFontSize);
    }

    void setupInitialCalendarState()
    {
        const QDate initialDate = QDate::currentDate();
        w.m_calendarPane->setSelectedDate(initialDate);
        w.m_calendarPane->dayTimeline()->setLocale(w.currentLocale());
        w.m_calendarPane->dayTimeline()->setDayViewTimeRange(
            w.m_preferencesController->preferences().dayViewTimeStart,
            w.m_preferencesController->preferences().dayViewTimeFinish);
        w.m_calendarPane->dayTimeline()->setDate(initialDate);
        w.m_calendarPane->dayTimeline()->installEventFilter(&w);
        w.m_calendarPane->tableWidgetCalendar()->installEventFilter(&w);
        w.m_calendarPane->listViewDay()->installEventFilter(&w);
        w.m_calendarPane->setEventsPaneVisible(w.m_preferencesController->eventsPaneVisible());
        w.updateViewToggleAction();
        w.refreshCollectionViews();
        restoreCalendarSplitter();
    }

    void restoreCalendarSplitter()
    {
        if (w.m_calendarSplitterState.isEmpty() ||
            !w.m_calendarPane->calendarSplitter()->restoreState(w.m_calendarSplitterState))
        {
            QTimer::singleShot(0, &w, [&window = w]() {
                const int availableWidth = window.m_calendarPane->calendarSplitter()->width();
                if (availableWidth <= 0)
                {
                    return;
                }
                const int leftWidth = qMin(qMax(320, availableWidth / 3), 460);
                window.m_calendarPane->calendarSplitter()->setSizes({leftWidth, qMax(240, availableWidth - leftWidth)});
            });
        }
    }

    MainWindow &w;
    Ui::MainWindow &ui;
    ApplicationContext &context;
    FontSizeController &fontSizeController;
};

void MainWindow::composeWindow()
{
    MainWindowComposer(*this, *m_ui, m_applicationContext, *m_fontSizeController).compose();
}
