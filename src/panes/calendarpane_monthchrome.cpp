#include "calendarpane.h"
#include "ui_calendarpane.h"

#include "eventoccurrences.h"
#include "eventdatetime.h"
#include "monthcalendarwidget.h"
#include "windowcontext.h"

#include <QCalendarWidget>
#include <QIcon>
#include <QMenu>
#include <QSignalBlocker>
#include <QTimeZone>
#include <QToolButton>

namespace {
QDate firstDateOfMonth(int year, int month)
{
    return QDate(year, month, 1);
}
QDate lastDateOfMonth(int year, int month)
{
    const QDate first = firstDateOfMonth(year, month);
    return first.isValid() ? first.addMonths(1).addDays(-1) : QDate();
}
} // namespace

void CalendarPane::renderMonthView()
{
    if (!m_selectedDate.isValid())
    {
        return;
    }

    const int selectedYear = m_selectedDate.year();
    const int selectedMonth = m_selectedDate.month();
    QHash<QDate, MonthCalendarWidget::DateIndicator> indicators;
    auto addIndicator = [&indicators](const QDate &date) {
        if (date.isValid())
        {
            MonthCalendarWidget::DateIndicator indicator = indicators.value(date);
            ++indicator.count;
            indicators[date] = indicator;
        }
    };
    auto shouldHighlight = [](CalendarUtils::HighlightMode mode, const QDate &date) {
        switch (mode)
        {
        case CalendarUtils::HighlightMode::Never:
            return false;
        case CalendarUtils::HighlightMode::Future:
            return date >= QDate::currentDate();
        case CalendarUtils::HighlightMode::Always:
        default:
            return true;
        }
    };

    const QDate monthStart = firstDateOfMonth(selectedYear, selectedMonth);
    const QDate monthEnd = lastDateOfMonth(selectedYear, selectedMonth);
    for (const EventOccurrence &event : m_events)
    {
        if (!isCalendarCollectionVisible(event.ref.storage.collectionId))
        {
            continue;
        }
        const QDate eventStart = event.start.date();
        const QDate displayEndDate = EventOccurrences::displayEndDate(event);
        const QDate eventEnd = displayEndDate.isValid() ? displayEndDate : eventStart;
        const CalendarUtils::HighlightMode mode =
            CalendarSnapshot::eventDisplaySnapshot(event).highlightMode;
        if (eventStart.isValid() && monthStart.isValid() && monthEnd.isValid() && eventStart <= monthEnd &&
            eventEnd >= monthStart)
        {
            const QDate firstMarkedDate = eventStart < monthStart ? monthStart : eventStart;
            const QDate lastMarkedDate = eventEnd > monthEnd ? monthEnd : eventEnd;
            for (QDate date = firstMarkedDate; date <= lastMarkedDate; date = date.addDays(1))
            {
                if (shouldHighlight(mode, date))
                {
                    addIndicator(date);
                }
            }
        }
    }

    for (const TaskSnapshot &task : m_tasks)
    {
        if (!isCalendarCollectionVisible(task.storage.collectionId) || task.todo.isNull() || !task.todo->hasDueDate())
        {
            continue;
        }

        const CalendarUtils::HighlightMode mode = CalendarSnapshot::taskDisplaySnapshot(task).highlightMode;
        const QDate dueDate = task.todo->dtDue().date();
        if (dueDate.year() == selectedYear && dueDate.month() == selectedMonth && shouldHighlight(mode, dueDate))
        {
            addIndicator(dueDate);
        }
    }

    const QLocale currentLocale = m_deps.context ? m_deps.context->currentLocale() : QLocale::system();
    const QSignalBlocker blocker(ui->tableWidgetCalendar);
    ui->tableWidgetCalendar->setFirstDayOfWeek(currentLocale.firstDayOfWeek());
    ui->tableWidgetCalendar->setSelectionMode(QCalendarWidget::SingleSelection);
    ui->tableWidgetCalendar->setSelectedDate(m_selectedDate);
    ui->tableWidgetCalendar->setCurrentPage(selectedYear, selectedMonth);
    ui->tableWidgetCalendar->setDateIndicators(indicators);
    ui->dayTimeline->setDate(m_selectedDate);
}

void CalendarPane::setupCalendarChrome()
{
    ui->tableWidgetCalendar->setVerticalHeaderFormat(QCalendarWidget::ISOWeekNumbers);
    ui->tableWidgetCalendar->setHorizontalHeaderFormat(QCalendarWidget::ShortDayNames);
    ui->tableWidgetCalendar->setGridVisible(false);
    ui->tableWidgetCalendar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->calendarNavigationBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->calendarSplitter->setChildrenCollapsible(false);
    ui->calendarSplitter->setStretchFactor(0, 0);
    ui->calendarSplitter->setStretchFactor(1, 1);

    ui->pushButtonPreviousCalendar->setText(tr("Prev"));
    ui->pushButtonTodayCalendar->setText(tr("Today"));
    ui->pushButtonNextCalendar->setText(tr("Next"));
    ui->pushButtonPreviousCalendar->setIcon(QIcon::fromTheme(QStringLiteral("go-previous")));
    ui->pushButtonTodayCalendar->setIcon(QIcon());
    ui->pushButtonNextCalendar->setIcon(QIcon::fromTheme(QStringLiteral("go-next")));
    ui->pushButtonPreviousCalendar->setLayoutDirection(Qt::LeftToRight);
    ui->pushButtonTodayCalendar->setLayoutDirection(Qt::LeftToRight);
    ui->pushButtonNextCalendar->setLayoutDirection(Qt::RightToLeft);
    for (QToolButton *button :
         {ui->pushButtonPreviousCalendar, ui->pushButtonTodayCalendar, ui->pushButtonNextCalendar})
    {
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    }
    ui->pushButtonTodayCalendar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    connect(ui->pushButtonPreviousCalendar, &QToolButton::clicked, this, &CalendarPane::gotoPreviousMonth);
    connect(ui->pushButtonTodayCalendar, &QToolButton::clicked, this, &CalendarPane::gotoToday);
    connect(ui->pushButtonNextCalendar, &QToolButton::clicked, this, &CalendarPane::gotoNextMonth);
    connect(ui->tableWidgetCalendar, &QCalendarWidget::clicked, this, [this](const QDate &date) {
        setSelectedDate(date);
        reloadCalendar();
    });
    connect(ui->tableWidgetCalendar, &QCalendarWidget::activated, this, [this](const QDate &date) {
        setSelectedDate(date);
        reloadCalendar();
        newEvent();
    });
    connect(ui->tableWidgetCalendar,
            &MonthCalendarWidget::dateContextMenuRequested,
            this,
            [this](const QDate &date, const QPoint &globalPos) {
                setSelectedDate(date);
                reloadCalendar();

                QMenu menu(this);
                QAction *newEventAction =
                    menu.addAction(QIcon::fromTheme(QStringLiteral("view-calendar-day")), tr("New Event"));
                QAction *newTaskAction =
                    menu.addAction(QIcon::fromTheme(QStringLiteral("view-calendar-tasks")), tr("New Task"));

                QAction *selectedAction = menu.exec(globalPos);
                if (selectedAction == newEventAction)
                {
                    newEvent();
                }
                else if (selectedAction == newTaskAction)
                {
                    newTask();
                }
            });
    connect(ui->tableWidgetCalendar, &QCalendarWidget::currentPageChanged, this, [this](int year, int month) {
        if (m_selectedDate.year() != year || m_selectedDate.month() != month)
        {
            const int day = qMin(m_selectedDate.day(), QDate(year, month, 1).daysInMonth());
            setSelectedDate(QDate(year, month, day));
        }
        reloadCalendar();
    });
}
