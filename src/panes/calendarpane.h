#ifndef CALENDARPANE_H
#define CALENDARPANE_H

#include "iactivepane.h"
#include "collectionvisibilityfilter.h"
#include "collectionpicker.h"
#include "calendarsnapshot.h"
#include "reloadcoordinator.h"
#include "storageresult.h"

#include <QDate>
#include <QLocale>
#include <QWidget>

namespace Ui {
class CalendarPane;
}

class EventReader;
class EventService;
class CollectionService;
class DayTimelineWidget;
class QLabel;
class QGridLayout;
class QLineEdit;
class QSplitter;
class QSortFilterProxyModel;
class QTableView;
class QToolButton;
class QVBoxLayout;
class PreferencesController;
class TaskService;
class TaskListModel;
class MonthCalendarWidget;
class WindowContext;

class CalendarPane : public QWidget, public IActivePane
{
    Q_OBJECT

public:
    struct Deps
    {
        // All pointers are non-owning. ApplicationContext owns the
        // services/readers for the window lifetime; MainWindow owns reload and
        // preferences coordinators; panes and their QObject-owned models stay
        // on the GUI thread. Null is accepted during default construction and
        // means the matching command is disabled/no-op until configure().
        const EventReader *eventReader = nullptr;
        const EventService *eventService = nullptr;
        const TaskService *taskService = nullptr;
        const CollectionService *collectionService = nullptr;
        ReloadCoordinator *reloads = nullptr;
        PreferencesController *preferences = nullptr;
        WindowContext *context = nullptr;
    };

    explicit CalendarPane(QWidget *parent = nullptr);
    explicit CalendarPane(const Deps &deps, QWidget *parent = nullptr);
    ~CalendarPane() override;

    void configure(const Deps &deps);

    QString displayName() const override;
    CollectionKind collectionKind() const override;
    CollectionVisibilityFilter &visibility();
    bool can(Capability capability) const override;
    void invoke(Capability capability) override;
    QString selectionStatusText() const override;
    int visibleItemCount() const override;

    QGridLayout *gridLayout() const;
    QSplitter *calendarSplitter() const;
    QWidget *calendarListPane() const;
    QVBoxLayout *verticalLayoutCalendarListPane() const;
    MonthCalendarWidget *tableWidgetCalendar() const;
    QWidget *calendarNavigationBar() const;
    QToolButton *previousCalendarButton() const;
    QToolButton *todayCalendarButton() const;
    QToolButton *nextCalendarButton() const;
    QWidget *eventsPane() const;
    QLineEdit *quickTaskLineEdit() const;
    QTableView *listViewDay() const;
    DayTimelineWidget *dayTimeline() const;
    QWidget *eventFindBar() const;
    QLineEdit *eventFindLineEdit() const;
    QLabel *eventFindStatusLabel() const;
    QToolButton *closeEventFindButton() const;
    QToolButton *eventFindNextButton() const;
    QToolButton *eventFindPrevButton() const;

    TaskListModel *taskListModel() const;
    QSortFilterProxyModel *proxyModelTasks() const;
    void setCalendarData(const QList<EventOccurrence> &events, const QList<TaskSnapshot> &tasks);
    void setSelectedDate(const QDate &date);
    QDate selectedDate() const;
    void renderMonthView();
    void newEvent(const QTime &startTime = QTime(), const QTime &endTime = QTime());
    void updateEvent(const EventOccurrence &event);
    void rescheduleEvent(const EventOccurrence &event, const QTime &startTime, const QTime &endTime);
    void quickAddTask(const QString &title);
    void newTask();
    void editTask(const TaskSnapshot &task);
    bool deleteSelectedTaskWithPrompt();
    bool deleteEventWithPrompt(const EventOccurrence &event);
    bool setEventCompleted(const EventOccurrence &event, bool completed);
    bool hasSelectedCalendarItem() const;
    void clearSelectedCalendarItem();
    bool editSelectedCalendarItem();
    bool toggleSelectedCalendarItemCompleted();
    bool deleteSelectedCalendarItem();
    bool selectAdjacentCalendarItem(int delta);
    bool moveSelectedDateBy(int days);
    void gotoNextMonth();
    void gotoPreviousMonth();
    void gotoToday();
    void setEventsPaneVisible(bool visible);
    bool eventsPaneVisible() const;
    void showFindBar();
    void hideFindBar();
    bool findEvent(bool forward);
    QList<EventOccurrence> sortedDayEvents(const QDate &date) const;
    QList<TaskSnapshot> visibleTasks() const;
    TaskSnapshot selectedTaskSnapshot() const;
    void refreshTaskAndTimelineModels();

Q_SIGNALS:
    void capabilitiesChanged();
    void selectionChanged();
    void itemCountChanged();
    void selectedDateChanged(const QDate &date);
    void readFailures(const QList<ReadFailure> &failures);
    void newEventRequested(const QTime &startTime, const QTime &endTime);
    void eventEditRequested(const EventOccurrence &event);
    void eventRescheduleRequested(const EventOccurrence &event,
                                        const QTime &startTime,
                                        const QTime &endTime);
    void quickTaskAddRequested(const QString &title);
    void newTaskRequested();
    void taskEditRequested(const TaskSnapshot &task);
    void taskDeleteRequested(const TaskSnapshot &task);
    void eventDeleteRequested(const EventOccurrence &event);
    void eventCompletionRequested(const EventOccurrence &event, bool completed);
    void taskCompletionSaveRequested(int row, const TaskSnapshot &task);

private:
    void setupTaskList();
    void setupCalendarChrome();
    void setupTimeline();
    void setupFindBar();
    void handleCalendarReloaded(const ReloadCoordinator::CalendarReloadPayload &payload);
    void handleTodayAdvanced();
    void reloadCalendar();
    bool canChangeEvent(const EventOccurrence &event) const;
    bool isCalendarCollectionVisible(const QString &collectionId) const;
    QString selectedEventStatusText(const EventOccurrence &event) const;
    QString selectedTaskStatusText(const TaskSnapshot &task) const;

    Ui::CalendarPane *ui = nullptr;
    Deps m_deps;
    CollectionVisibilityFilter m_visibility;
    TaskListModel *m_taskListModel = nullptr;
    QSortFilterProxyModel *m_proxyModelTasks = nullptr;
    QList<EventOccurrence> m_events;
    QList<TaskSnapshot> m_tasks;
    QDate m_selectedDate;
    int m_visibleItemCount = 0;
    bool m_eventsPaneVisible = true;
    bool m_findVisible = false;
};

#endif // CALENDARPANE_H
