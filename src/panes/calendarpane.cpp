#include "calendarpane.h"
#include "ui_calendarpane.h"

#include "eventoccurrences.h"
#include "eventdatetime.h"
#include "collectionservice.h"
#include "reloadcoordinator.h"
#include "preferencescontroller.h"

#include "daytimelinewidget.h"
#include "monthcalendarwidget.h"
#include "tasklistmodel.h"
#include "windowcontext.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QCalendarWidget>
#include <QDateTime>
#include <QFrame>
#include <QHeaderView>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QTimeZone>
#include <QToolButton>

#include <algorithm>

namespace {

bool eventStartsBefore(const EventOccurrence &first, const EventOccurrence &second)
{
    return first.start.time() < second.start.time();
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

bool sameOccurrence(const EventOccurrence &first, const EventOccurrence &second)
{
    return first.ref.storage.collectionId == second.ref.storage.collectionId &&
           first.ref.storage.href == second.ref.storage.href && first.ref.uid == second.ref.uid &&
           first.start == second.start;
}

bool sameTask(const TaskSnapshot &first, const TaskSnapshot &second)
{
    return first.storage.collectionId == second.storage.collectionId && first.storage.href == second.storage.href &&
           first.uid == second.uid;
}

bool taskOccursOn(const TaskSnapshot &task, const QDate &date)
{
    if (task.todo.isNull() || !date.isValid() || !task.todo->hasDueDate())
    {
        return false;
    }
    return task.todo->dtDue().date() == date;
}

QTime taskSortTime(const TaskSnapshot &task)
{
    if (task.todo.isNull() || !task.todo->hasDueDate())
    {
        return QTime(23, 59);
    }
    const QTime dueTime = task.todo->dtDue(true).time();
    return dueTime.isValid() ? dueTime : QTime(23, 59);
}

QString priorityStatusText(int priority)
{
    switch (EventDateTime::normalizedPriority(priority))
    {
    case 1:
        return CalendarPane::tr("Priority: High");
    case 9:
        return CalendarPane::tr("Priority: Low");
    default:
        return CalendarPane::tr("Priority: Medium");
    }
}

} // namespace

CalendarPane::CalendarPane(QWidget *parent)
    : CalendarPane(Deps(), parent)
{}

CalendarPane::CalendarPane(const Deps &deps, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CalendarPane)
    , m_deps(deps)
{
    ui->setupUi(this);
    setupCalendarChrome();
    setupTaskList();
    setupTimeline();
    setupFindBar();
    configure(deps);
    connect(&m_visibility, &CollectionVisibilityFilter::changed, this, [this]() {
        refreshTaskAndTimelineModels();
        Q_EMIT capabilitiesChanged();
        Q_EMIT itemCountChanged();
    });
}

void CalendarPane::configure(const Deps &deps)
{
    if (m_deps.reloads)
    {
        disconnect(m_deps.reloads, nullptr, this, nullptr);
    }
    m_deps = deps;
    if (m_taskListModel && m_deps.context)
    {
        m_taskListModel->setCollectionSummaryProvider([context = m_deps.context](const QString &collectionId) {
            return context->collectionSummary(CollectionKind::Calendar, collectionId);
        });
    }
    if (m_deps.reloads)
    {
        connect(m_deps.reloads,
                &ReloadCoordinator::calendarReloaded,
                this,
                &CalendarPane::handleCalendarReloaded,
                Qt::UniqueConnection);
        connect(m_deps.reloads,
                &ReloadCoordinator::todayAdvanced,
                this,
                &CalendarPane::handleTodayAdvanced,
                Qt::UniqueConnection);
    }
}

CalendarPane::~CalendarPane()
{
    delete ui;
}

QString CalendarPane::displayName() const
{
    return tr("Calendar");
}

CollectionKind CalendarPane::collectionKind() const
{
    return CollectionKind::Calendar;
}

CollectionVisibilityFilter &CalendarPane::visibility()
{
    return m_visibility;
}

bool CalendarPane::can(Capability capability) const
{
    switch (capability)
    {
    case Capability::Find:
    case Capability::FindNext:
    case Capability::FindPrev:
        return true;
    case Capability::Delete:
    case Capability::Edit:
        return hasSelectedCalendarItem();
    }
    return false;
}

void CalendarPane::invoke(Capability capability)
{
    switch (capability)
    {
    case Capability::Delete:
        deleteSelectedCalendarItem();
        return;
    case Capability::Edit:
        editSelectedCalendarItem();
        return;
    case Capability::Find:
        showFindBar();
        return;
    case Capability::FindNext:
        findEvent(true);
        return;
    case Capability::FindPrev:
        findEvent(false);
        return;
    }
}

QString CalendarPane::selectionStatusText() const
{
    const EventOccurrence event = ui->dayTimeline->selectedEvent();
    if (CalendarSnapshot::hasEventSnapshot(event) && !event.ref.storage.href.isEmpty())
    {
        return selectedEventStatusText(event);
    }
    const TaskSnapshot task = selectedTaskSnapshot();
    if (!task.todo.isNull())
    {
        return selectedTaskStatusText(task);
    }
    return tr("%1 event(s), %2 task(s)")
        .arg(sortedDayEvents(m_selectedDate).size())
        .arg(m_proxyModelTasks ? m_proxyModelTasks->rowCount() : 0);
}

int CalendarPane::visibleItemCount() const
{
    return m_visibleItemCount;
}

QGridLayout *CalendarPane::gridLayout() const
{
    return ui->gridLayout;
}

QSplitter *CalendarPane::calendarSplitter() const
{
    return ui->calendarSplitter;
}

QWidget *CalendarPane::calendarListPane() const
{
    return ui->calendarListPane;
}

QVBoxLayout *CalendarPane::verticalLayoutCalendarListPane() const
{
    return ui->verticalLayoutCalendarListPane;
}

MonthCalendarWidget *CalendarPane::tableWidgetCalendar() const
{
    return ui->tableWidgetCalendar;
}

QWidget *CalendarPane::calendarNavigationBar() const
{
    return ui->calendarNavigationBar;
}

QToolButton *CalendarPane::previousCalendarButton() const
{
    return ui->pushButtonPreviousCalendar;
}

QToolButton *CalendarPane::todayCalendarButton() const
{
    return ui->pushButtonTodayCalendar;
}

QToolButton *CalendarPane::nextCalendarButton() const
{
    return ui->pushButtonNextCalendar;
}

QWidget *CalendarPane::eventsPane() const
{
    return ui->eventsPane;
}

QLineEdit *CalendarPane::quickTaskLineEdit() const
{
    return ui->lineEditQuickTask;
}

QTableView *CalendarPane::listViewDay() const
{
    return ui->listViewDay;
}

DayTimelineWidget *CalendarPane::dayTimeline() const
{
    return ui->dayTimeline;
}

QWidget *CalendarPane::eventFindBar() const
{
    return ui->widgetEventFindBar;
}

QLineEdit *CalendarPane::eventFindLineEdit() const
{
    return ui->lineEditEventFind;
}

QLabel *CalendarPane::eventFindStatusLabel() const
{
    return ui->labelEventFindStatus;
}

QToolButton *CalendarPane::closeEventFindButton() const
{
    return ui->toolButtonCloseEventFind;
}

QToolButton *CalendarPane::eventFindNextButton() const
{
    return ui->toolButtonEventFindNext;
}

QToolButton *CalendarPane::eventFindPrevButton() const
{
    return ui->toolButtonEventFindPrev;
}

TaskListModel *CalendarPane::taskListModel() const
{
    return m_taskListModel;
}

QSortFilterProxyModel *CalendarPane::proxyModelTasks() const
{
    return m_proxyModelTasks;
}

void CalendarPane::setCalendarData(const QList<EventOccurrence> &events, const QList<TaskSnapshot> &tasks)
{
    m_events = events;
    m_tasks = tasks;
    refreshTaskAndTimelineModels();
    renderMonthView();
}

void CalendarPane::setSelectedDate(const QDate &date)
{
    if (!date.isValid())
    {
        return;
    }
    m_selectedDate = date;
    ui->dayTimeline->setDate(date);
    refreshTaskAndTimelineModels();
    renderMonthView();
    Q_EMIT selectedDateChanged(date);
}

QDate CalendarPane::selectedDate() const
{
    return m_selectedDate;
}

void CalendarPane::newEvent(const QTime &initialStartTime, const QTime &initialEndTime)
{
    Q_EMIT newEventRequested(initialStartTime, initialEndTime);
}

void CalendarPane::updateEvent(const EventOccurrence &selectedEvent)
{
    Q_EMIT eventEditRequested(selectedEvent);
}

void CalendarPane::rescheduleEvent(const EventOccurrence &currentEvent,
                                         const QTime &startTime,
                                         const QTime &endTime)
{
    Q_EMIT eventRescheduleRequested(currentEvent, startTime, endTime);
}

void CalendarPane::quickAddTask(const QString &title)
{
    Q_EMIT quickTaskAddRequested(title);
}

void CalendarPane::newTask()
{
    Q_EMIT newTaskRequested();
}

void CalendarPane::editTask(const TaskSnapshot &task)
{
    Q_EMIT taskEditRequested(task);
}

bool CalendarPane::deleteSelectedTaskWithPrompt()
{
    const TaskSnapshot task = selectedTaskSnapshot();
    Q_EMIT taskDeleteRequested(task);
    return task.storage.isValid() && !task.todo.isNull();
}

bool CalendarPane::deleteEventWithPrompt(const EventOccurrence &event)
{
    Q_EMIT eventDeleteRequested(event);
    return !event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event);
}

bool CalendarPane::setEventCompleted(const EventOccurrence &event, bool completed)
{
    Q_EMIT eventCompletionRequested(event, completed);
    return !event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event);
}

bool CalendarPane::hasSelectedCalendarItem() const
{
    const EventOccurrence event = ui->dayTimeline->selectedEvent();
    return (!event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event)) ||
           !selectedTaskSnapshot().todo.isNull();
}

void CalendarPane::clearSelectedCalendarItem()
{
    ui->dayTimeline->clearSelection();
    ui->listViewDay->clearSelection();
    Q_EMIT selectionChanged();
    Q_EMIT capabilitiesChanged();
}

bool CalendarPane::editSelectedCalendarItem()
{
    const EventOccurrence event = ui->dayTimeline->selectedEvent();
    if (!event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event))
    {
        updateEvent(event);
        return true;
    }

    const TaskSnapshot task = selectedTaskSnapshot();
    if (!task.todo.isNull())
    {
        editTask(task);
        return true;
    }

    return false;
}

bool CalendarPane::toggleSelectedCalendarItemCompleted()
{
    const EventOccurrence event = ui->dayTimeline->selectedEvent();
    if (!event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event))
    {
        return setEventCompleted(event,
                                       !CalendarSnapshot::eventDisplaySnapshot(event).completed);
    }

    const QModelIndex index = ui->listViewDay->currentIndex();
    if (!index.isValid() || !m_proxyModelTasks || !m_taskListModel)
    {
        return false;
    }

    const QModelIndex sourceIndex = m_proxyModelTasks->mapToSource(index);
    if (!sourceIndex.isValid())
    {
        return false;
    }

    const bool completed = m_taskListModel->index(sourceIndex.row(), 0).data(Qt::CheckStateRole).toInt() == Qt::Checked;
    return m_taskListModel->setData(
        m_taskListModel->index(sourceIndex.row(), 0), completed ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
}

bool CalendarPane::deleteSelectedCalendarItem()
{
    const EventOccurrence event = ui->dayTimeline->selectedEvent();
    if (!event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event))
    {
        return deleteEventWithPrompt(event);
    }
    return deleteSelectedTaskWithPrompt();
}

bool CalendarPane::selectAdjacentCalendarItem(int delta)
{
    if (delta == 0 || !m_selectedDate.isValid())
    {
        return false;
    }

    struct CalendarItem
    {
        enum class Type
        {
            Event,
            Task
        };

        Type type;
        QTime sortTime;
        EventOccurrence event;
        TaskSnapshot task;
        QModelIndex taskIndex;
    };

    QList<CalendarItem> items;
    for (const EventOccurrence &event : sortedDayEvents(m_selectedDate))
    {
        CalendarItem item;
        item.type = CalendarItem::Type::Event;
        item.sortTime = event.start.time();
        item.event = event;
        items.append(item);
    }

    for (int row = 0; m_proxyModelTasks && row < m_proxyModelTasks->rowCount(); ++row)
    {
        const QModelIndex proxyIndex = m_proxyModelTasks->index(row, 1);
        const QModelIndex sourceIndex = m_proxyModelTasks->mapToSource(proxyIndex);
        if (!sourceIndex.isValid())
        {
            continue;
        }

        const TaskSnapshot task = m_taskListModel->getTaskSnapshot(sourceIndex.row());
        if (!taskOccursOn(task, m_selectedDate))
        {
            continue;
        }

        CalendarItem item;
        item.type = CalendarItem::Type::Task;
        item.sortTime = taskSortTime(task);
        item.task = task;
        item.taskIndex = proxyIndex;
        items.append(item);
    }

    if (items.isEmpty())
    {
        return false;
    }

    std::sort(items.begin(), items.end(), [](const CalendarItem &first, const CalendarItem &second) {
        if (first.sortTime != second.sortTime)
        {
            return first.sortTime < second.sortTime;
        }
        return static_cast<int>(first.type) < static_cast<int>(second.type);
    });

    int currentIndex = -1;
    const EventOccurrence selectedEvent = ui->dayTimeline->selectedEvent();
    const TaskSnapshot currentTask = selectedTaskSnapshot();
    for (int i = 0; i < items.size(); ++i)
    {
        const CalendarItem &item = items.at(i);
        if (item.type == CalendarItem::Type::Event &&
            CalendarSnapshot::hasEventSnapshot(selectedEvent) &&
            sameOccurrence(item.event, selectedEvent))
        {
            currentIndex = i;
            break;
        }
        if (item.type == CalendarItem::Type::Task && !currentTask.todo.isNull() && sameTask(item.task, currentTask))
        {
            currentIndex = i;
            break;
        }
    }

    const int nextIndex =
        currentIndex < 0 ? (delta > 0 ? 0 : items.size() - 1) : (currentIndex + delta + items.size()) % items.size();
    const CalendarItem item = items.at(nextIndex);
    if (item.type == CalendarItem::Type::Event)
    {
        return ui->dayTimeline->selectEvent(item.event);
    }

    QItemSelectionModel *selectionModel = ui->listViewDay->selectionModel();
    if (!selectionModel)
    {
        return false;
    }

    selectionModel->setCurrentIndex(item.taskIndex, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    ui->listViewDay->scrollTo(item.taskIndex, QAbstractItemView::EnsureVisible);
    return true;
}

bool CalendarPane::moveSelectedDateBy(int days)
{
    const QDate targetDate = m_selectedDate.addDays(days);
    if (!targetDate.isValid())
    {
        return false;
    }

    setSelectedDate(targetDate);
    reloadCalendar();
    return true;
}

void CalendarPane::gotoNextMonth()
{
    setSelectedDate(QDate(m_selectedDate.year(), m_selectedDate.month(), 1).addMonths(1));
    reloadCalendar();
}

void CalendarPane::gotoPreviousMonth()
{
    setSelectedDate(QDate(m_selectedDate.year(), m_selectedDate.month(), 1).addMonths(-1));
    reloadCalendar();
}

void CalendarPane::gotoToday()
{
    setSelectedDate(QDate::currentDate());
    reloadCalendar();
}

void CalendarPane::setEventsPaneVisible(bool visible)
{
    m_eventsPaneVisible = visible;
    ui->eventsPane->setVisible(visible);
    ui->widgetEventFindBar->setVisible(m_findVisible && visible);
}

bool CalendarPane::eventsPaneVisible() const
{
    return m_eventsPaneVisible;
}

QList<EventOccurrence> CalendarPane::sortedDayEvents(const QDate &date) const
{
    QList<EventOccurrence> dayList;
    for (const EventOccurrence &occurrence : m_events)
    {
        if (!m_visibility.isVisible(occurrence.ref.storage.collectionId))
        {
            continue;
        }
        if (EventOccurrences::overlapsDate(occurrence, date))
        {
            dayList.append(occurrence);
        }
    }
    std::sort(
        dayList.begin(), dayList.end(), [](const EventOccurrence &first, const EventOccurrence &second) {
            return eventStartsBefore(first, second);
        });
    return dayList;
}

QList<TaskSnapshot> CalendarPane::visibleTasks() const
{
    QList<TaskSnapshot> visibleTasks;
    for (const TaskSnapshot &task : m_tasks)
    {
        if (m_visibility.isVisible(task.storage.collectionId))
        {
            visibleTasks.append(task);
        }
    }
    return visibleTasks;
}

TaskSnapshot CalendarPane::selectedTaskSnapshot() const
{
    if (!ui->listViewDay->selectionModel() || !m_proxyModelTasks || !m_taskListModel)
    {
        return {};
    }

    const QModelIndex index = ui->listViewDay->currentIndex();
    if (!index.isValid() || !ui->listViewDay->selectionModel()->isSelected(index))
    {
        return {};
    }

    const QModelIndex sourceIndex = m_proxyModelTasks->mapToSource(index);
    return sourceIndex.isValid() ? m_taskListModel->getTaskSnapshot(sourceIndex.row()) : TaskSnapshot();
}

void CalendarPane::refreshTaskAndTimelineModels()
{
    if (m_taskListModel)
    {
        m_taskListModel->setTaskSnapshots(visibleTasks());
    }
    ui->dayTimeline->setEvents(sortedDayEvents(m_selectedDate));
    m_visibleItemCount = sortedDayEvents(m_selectedDate).size() +
                         (m_proxyModelTasks ? m_proxyModelTasks->rowCount() : visibleTasks().size());
    Q_EMIT itemCountChanged();
    Q_EMIT selectionChanged();
}

void CalendarPane::handleCalendarReloaded(const ReloadCoordinator::CalendarReloadPayload &payload)
{
    setCalendarData(payload.eventList, payload.taskList);
    Q_EMIT itemCountChanged();
    if (!payload.readFailures.isEmpty())
    {
        Q_EMIT readFailures(payload.readFailures);
    }
}

void CalendarPane::handleTodayAdvanced()
{
    const QDate today = QDate::currentDate();
    if (m_selectedDate == today.addDays(-1))
    {
        setSelectedDate(today);
    }
    else
    {
        renderMonthView();
    }
}

void CalendarPane::reloadCalendar()
{
    if (m_deps.reloads)
    {
        const QDate date = m_selectedDate.isValid() ? m_selectedDate : QDate::currentDate();
        m_deps.reloads->setCalendarWindow(firstDateOfMonth(date.year(), date.month()),
                                          lastDateOfMonth(date.year(), date.month()),
                                          QDate::currentDate());
        m_deps.reloads->reloadCalendar();
    }
}

bool CalendarPane::canChangeEvent(const EventOccurrence &event) const
{
    return !event.ref.storage.href.isEmpty() && CalendarSnapshot::hasEventSnapshot(event) &&
           m_deps.collectionService &&
           m_deps.collectionService->isCalendarWritable(event.ref.storage.collectionId);
}

bool CalendarPane::isCalendarCollectionVisible(const QString &collectionId) const
{
    return m_visibility.isVisible(collectionId);
}

QString CalendarPane::selectedEventStatusText(const EventOccurrence &event) const
{
    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    const CollectionSummary collection =
        m_deps.context
            ? m_deps.context->collectionSummary(CollectionKind::Calendar, event.ref.storage.collectionId)
            : CollectionSummary{event.ref.storage.collectionId, event.ref.storage.collectionId, {}};
    const EventDisplaySnapshot display = CalendarSnapshot::eventDisplaySnapshot(event);
    Q_UNUSED(currentLocale);
    Q_UNUSED(display);
    return tr("Calendar: %1").arg(collection.displayName);
}

QString CalendarPane::selectedTaskStatusText(const TaskSnapshot &task) const
{
    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    const CollectionSummary collection =
        m_deps.context ? m_deps.context->collectionSummary(CollectionKind::Calendar, task.storage.collectionId)
                       : CollectionSummary{task.storage.collectionId, task.storage.collectionId, {}};
    QStringList parts;
    parts.append(tr("Calendar: %1").arg(collection.displayName));

    if (!task.todo.isNull() && task.todo->hasDueDate() && task.todo->dtDue().isValid())
    {
        parts.append(tr("Due: %1").arg(currentLocale.toString(task.todo->dtDue().date(), QLocale::ShortFormat)));
    }
    if (!task.todo.isNull())
    {
        const TaskDisplaySnapshot display = CalendarSnapshot::taskDisplaySnapshot(task);
        parts.append(display.completed ? tr("Completed") : tr("Open"));
        parts.append(priorityStatusText(display.priority));
    }

    return parts.join(QStringLiteral(" | "));
}
