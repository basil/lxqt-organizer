#ifndef CALENDARRECURRENCE_H
#define CALENDARRECURRENCE_H

#include <QDate>
#include <QList>

namespace CalendarUtils {

enum class HighlightMode
{
    Always,
    Never,
    Future,
    Holiday
};

enum class RecurrenceFrequency
{
    Daily = 0,
    Weekly = 1,
    Monthly = 2,
    Yearly = 3
};

enum class RecurrenceEndMode
{
    Never = 0,
    OnDate = 1,
    AfterCount = 2
};

enum class MonthlyRecurrencePattern
{
    DayOfMonth = 0,
    DayFromEndOfMonth = 1,
    WorkdayOfMonth = 2,
    WorkdayFromEndOfMonth = 3,
    WeekdayOfMonth = 4,
    WeekdayFromEndOfMonth = 5
};

struct MonthlyPosition
{
    int ordinal = 0;
    int weekday = 0;

    bool operator==(const MonthlyPosition &) const = default;
};

struct RecurrenceRule
{
    bool repeats = false;
    RecurrenceFrequency frequency = RecurrenceFrequency::Daily;
    int interval = 1;
    int count = 2;
    RecurrenceEndMode endMode = RecurrenceEndMode::Never;
    QDate endDate;
    int weekStart = 1;
    QList<int> weeklyDays;
    MonthlyRecurrencePattern monthlyPattern = MonthlyRecurrencePattern::DayOfMonth;
    int monthlyDay = 0;
    int monthlyOrdinal = 0;
    int monthlyWeekday = 0;
    QList<int> monthlyDays;
    QList<MonthlyPosition> monthlyPositions;
    QList<int> yearlyMonths;
    QList<int> yearlyDates;
    QList<int> yearlyDays;
    QList<MonthlyPosition> yearlyPositions;
    QList<int> weekNumbers;
    QList<int> setPositions;

    bool operator==(const RecurrenceRule &) const = default;
};

} // namespace CalendarUtils

#endif // CALENDARRECURRENCE_H
