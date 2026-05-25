#include "calendarutils.h"

#include <QDateTime>
#include <QBitArray>
#include <QTimeZone>

#include <KCalendarCore/Duration>
#include <KCalendarCore/Recurrence>
#include <KCalendarCore/RecurrenceRule>


namespace {

QDateTime allDayDateTime(const QDate &date, const QDateTime &previous)
{
    const QTime time(0, 0);
    if (previous.timeSpec() != Qt::LocalTime && previous.timeZone().isValid())
    {
        return QDateTime(date, time, previous.timeZone());
    }
    return QDateTime(date, time);
}

int allDayDurationDays(const QDateTime &start, const QDateTime &end, bool allDay)
{
    if (!start.isValid())
    {
        return 1;
    }

    const QDate startDate = allDay ? start.date() : CalendarUtils::displayDateTime(start).date();
    const QDateTime effectiveEnd = end.isValid() ? end : start.addDays(1);
    const QDate endDate = allDay ? effectiveEnd.date() : CalendarUtils::displayDateTime(effectiveEnd).date();
    if (!startDate.isValid() || !endDate.isValid())
    {
        return 1;
    }

    const int days = startDate.daysTo(endDate);
    if (allDay || effectiveEnd.time() == QTime(0, 0))
    {
        return qMax(1, days);
    }
    return qMax(1, days + 1);
}

CalendarUtils::RecurrenceFrequency frequencyFromRecurrenceType(int type)
{
    switch (type)
    {
    case KCalendarCore::Recurrence::rWeekly:
        return CalendarUtils::RecurrenceFrequency::Weekly;
    case KCalendarCore::Recurrence::rMonthlyDay:
    case KCalendarCore::Recurrence::rMonthlyPos:
        return CalendarUtils::RecurrenceFrequency::Monthly;
    case KCalendarCore::Recurrence::rYearlyDay:
    case KCalendarCore::Recurrence::rYearlyMonth:
    case KCalendarCore::Recurrence::rYearlyPos:
        return CalendarUtils::RecurrenceFrequency::Yearly;
    case KCalendarCore::Recurrence::rDaily:
    default:
        return CalendarUtils::RecurrenceFrequency::Daily;
    }
}

int normalizedWeekday(int weekday)
{
    return weekday >= 1 && weekday <= 7 ? weekday : 1;
}

QBitArray weeklyDayBits(const QList<int> &weekdays)
{
    QBitArray days(7);
    for (int weekday : weekdays)
    {
        weekday = normalizedWeekday(weekday);
        days.setBit(weekday - 1);
    }
    return days;
}

QList<int> weekdaysFromBits(const QBitArray &bits)
{
    QList<int> weekdays;
    const int count = qMin(bits.size(), 7);
    for (int i = 0; i < count; ++i)
    {
        if (bits.testBit(i))
        {
            weekdays.append(i + 1);
        }
    }
    return weekdays;
}

bool isWorkdaySet(const QList<KCalendarCore::RecurrenceRule::WDayPos> &days)
{
    if (days.size() != 5)
    {
        return false;
    }

    QBitArray workdays(7);
    for (const KCalendarCore::RecurrenceRule::WDayPos &day : days)
    {
        if (day.pos() != 0 || day.day() < 1 || day.day() > 5)
        {
            return false;
        }
        workdays.setBit(day.day() - 1);
    }

    for (int weekday = 1; weekday <= 5; ++weekday)
    {
        if (!workdays.testBit(weekday - 1))
        {
            return false;
        }
    }
    return true;
}

QList<KCalendarCore::RecurrenceRule::WDayPos> workdayPositions()
{
    QList<KCalendarCore::RecurrenceRule::WDayPos> days;
    for (int weekday = 1; weekday <= 5; ++weekday)
    {
        days.append(KCalendarCore::RecurrenceRule::WDayPos(0, weekday));
    }
    return days;
}

bool hasValidMonthlyPositions(const QList<CalendarUtils::MonthlyPosition> &positions)
{
    if (positions.isEmpty())
    {
        return false;
    }

    for (const CalendarUtils::MonthlyPosition &position : positions)
    {
        if (position.ordinal == 0 || position.weekday < 1 || position.weekday > 7)
        {
            return false;
        }
    }
    return true;
}

QList<KCalendarCore::RecurrenceRule::WDayPos>
recurrencePositions(const QList<CalendarUtils::MonthlyPosition> &positions, bool allowZeroOrdinal = false)
{
    QList<KCalendarCore::RecurrenceRule::WDayPos> result;
    for (const CalendarUtils::MonthlyPosition &position : positions)
    {
        if ((allowZeroOrdinal || position.ordinal != 0) && position.weekday >= 1 && position.weekday <= 7)
        {
            result.append(KCalendarCore::RecurrenceRule::WDayPos(position.ordinal, position.weekday));
        }
    }
    return result;
}

QList<CalendarUtils::MonthlyPosition> monthlyPositions(const QList<KCalendarCore::RecurrenceRule::WDayPos> &positions,
                                                       bool allowZeroOrdinal = false)
{
    QList<CalendarUtils::MonthlyPosition> result;
    for (const KCalendarCore::RecurrenceRule::WDayPos &position : positions)
    {
        if (position.day() >= 1 && position.day() <= 7 && (allowZeroOrdinal || position.pos() != 0))
        {
            result.append(CalendarUtils::MonthlyPosition{position.pos(), position.day()});
        }
    }
    return result;
}

void applyMonthlyRecurrenceRule(KCalendarCore::Recurrence *recurrence, const CalendarUtils::RecurrenceRule &rule)
{
    if (!recurrence)
    {
        return;
    }

    if (!rule.monthlyDays.isEmpty())
    {
        recurrence->setMonthlyDate(rule.monthlyDays);
        return;
    }

    if (hasValidMonthlyPositions(rule.monthlyPositions))
    {
        for (const CalendarUtils::MonthlyPosition &position : rule.monthlyPositions)
        {
            recurrence->addMonthlyPos(position.ordinal, position.weekday);
        }
        return;
    }

    switch (rule.monthlyPattern)
    {
    case CalendarUtils::MonthlyRecurrencePattern::DayFromEndOfMonth:
        recurrence->setMonthlyDate(QList<int>{-qMax(1, rule.monthlyDay)});
        break;
    case CalendarUtils::MonthlyRecurrencePattern::WorkdayOfMonth:
    case CalendarUtils::MonthlyRecurrencePattern::WorkdayFromEndOfMonth:
        if (KCalendarCore::RecurrenceRule *rrule = recurrence->defaultRRule())
        {
            rrule->setByDays(workdayPositions());
            rrule->setBySetPos(
                QList<int>{rule.monthlyPattern == CalendarUtils::MonthlyRecurrencePattern::WorkdayFromEndOfMonth
                               ? -qMax(1, rule.monthlyOrdinal)
                               : qMax(1, rule.monthlyOrdinal)});
        }
        break;
    case CalendarUtils::MonthlyRecurrencePattern::WeekdayOfMonth:
        recurrence->addMonthlyPos(qMax(1, rule.monthlyOrdinal), normalizedWeekday(rule.monthlyWeekday));
        break;
    case CalendarUtils::MonthlyRecurrencePattern::WeekdayFromEndOfMonth:
        recurrence->addMonthlyPos(-qMax(1, rule.monthlyOrdinal), normalizedWeekday(rule.monthlyWeekday));
        break;
    case CalendarUtils::MonthlyRecurrencePattern::DayOfMonth:
    default:
        if (rule.monthlyDay > 0)
        {
            recurrence->setMonthlyDate(QList<int>{rule.monthlyDay});
        }
        break;
    }
}

void applyYearlyRecurrenceRule(KCalendarCore::Recurrence *recurrence, const CalendarUtils::RecurrenceRule &rule)
{
    if (!recurrence)
    {
        return;
    }

    if (!rule.yearlyMonths.isEmpty())
    {
        recurrence->setYearlyMonth(rule.yearlyMonths);
    }
    if (!rule.yearlyDates.isEmpty())
    {
        recurrence->setYearlyDate(rule.yearlyDates);
    }
    if (!rule.yearlyDays.isEmpty())
    {
        recurrence->setYearlyDay(rule.yearlyDays);
    }
    if (KCalendarCore::RecurrenceRule *rrule = recurrence->defaultRRule())
    {
        const QList<KCalendarCore::RecurrenceRule::WDayPos> positions = recurrencePositions(rule.yearlyPositions, true);
        if (!positions.isEmpty())
        {
            rrule->setByDays(positions);
        }
        if (!rule.weekNumbers.isEmpty())
        {
            rrule->setByWeekNumbers(rule.weekNumbers);
        }
        if (!rule.setPositions.isEmpty())
        {
            rrule->setBySetPos(rule.setPositions);
        }
    }
}

void applyRecurrenceRule(KCalendarCore::Recurrence *recurrence,
                         const QDateTime &startDateTime,
                         bool allDay,
                         const CalendarUtils::RecurrenceRule &rule)
{
    if (!recurrence)
    {
        return;
    }

    if (!rule.repeats || rule.interval < 1 || !startDateTime.isValid())
    {
        recurrence->unsetRecurs();
        return;
    }

    recurrence->setStartDateTime(startDateTime, allDay);
    switch (rule.frequency)
    {
    case CalendarUtils::RecurrenceFrequency::Weekly:
        if (rule.weeklyDays.isEmpty())
        {
            recurrence->setWeekly(rule.interval, normalizedWeekday(rule.weekStart));
        }
        else
        {
            recurrence->setWeekly(rule.interval, weeklyDayBits(rule.weeklyDays), normalizedWeekday(rule.weekStart));
        }
        if (!rule.setPositions.isEmpty())
        {
            if (KCalendarCore::RecurrenceRule *rrule = recurrence->defaultRRule())
            {
                rrule->setBySetPos(rule.setPositions);
            }
        }
        break;
    case CalendarUtils::RecurrenceFrequency::Monthly:
        recurrence->setMonthly(rule.interval);
        applyMonthlyRecurrenceRule(recurrence, rule);
        break;
    case CalendarUtils::RecurrenceFrequency::Yearly:
        recurrence->setYearly(rule.interval);
        applyYearlyRecurrenceRule(recurrence, rule);
        break;
    case CalendarUtils::RecurrenceFrequency::Daily:
    default:
        recurrence->setDaily(rule.interval);
        break;
    }

    if (rule.endMode == CalendarUtils::RecurrenceEndMode::OnDate && rule.endDate.isValid())
    {
        recurrence->setEndDate(rule.endDate);
    }
    else if (rule.endMode == CalendarUtils::RecurrenceEndMode::AfterCount && rule.count >= 1)
    {
        recurrence->setDuration(rule.count);
    }
}

} // namespace

namespace CalendarUtils {

QDateTime displayDateTime(const QDateTime &dateTime)
{
    if (!dateTime.isValid())
    {
        return {};
    }
    if (dateTime.timeSpec() == Qt::UTC || dateTime.timeSpec() == Qt::TimeZone)
    {
        return dateTime.toTimeZone(QTimeZone::systemTimeZone());
    }
    return dateTime;
}

QDateTime editedDateTime(const QDate &date, const QTime &time, const QDateTime &previous)
{
    if (previous.timeSpec() == Qt::UTC)
    {
        return QDateTime(date, time, QTimeZone::systemTimeZone()).toUTC();
    }
    if (previous.timeSpec() == Qt::TimeZone && previous.timeZone().isValid())
    {
        return QDateTime(date, time, previous.timeZone());
    }
    return QDateTime(date, time);
}

KCalendarCore::Event::Ptr createEvent()
{
    KCalendarCore::Event::Ptr event(new KCalendarCore::Event);
    event->setCreated(QDateTime::currentDateTimeUtc());
    return event;
}

QDate parseDate(const QString &value)
{
    QDate date = QDate::fromString(value);
    if (!date.isValid())
    {
        date = QDate::fromString(value, Qt::ISODate);
    }
    if (!date.isValid())
    {
        date = QDate::fromString(value, QStringLiteral("yyyyMMdd"));
    }
    return date;
}

QTime parseTime(const QString &value)
{
    QTime time = QTime::fromString(value);
    if (!time.isValid())
    {
        time = QTime::fromString(value, QStringLiteral("HHmmss"));
    }
    if (!time.isValid())
    {
        time = QTime::fromString(value, QStringLiteral("HH:mm:ss"));
    }
    return time.isValid() ? time : QTime(0, 0);
}

int normalizedPriority(int priority)
{
    if (priority > 0 && priority <= 3)
    {
        return 1;
    }
    if (priority >= 7)
    {
        return 9;
    }
    return 5;
}

RecurrenceRule
recurrenceRule(const KCalendarCore::Incidence::Ptr &incidence, const QDate &defaultEndDate, int defaultWeekStart)
{
    RecurrenceRule rule;
    rule.endDate = defaultEndDate.isValid() ? defaultEndDate : QDate::currentDate().addMonths(1);
    rule.weekStart = defaultWeekStart;

    if (incidence.isNull() || !incidence->recurs())
    {
        return rule;
    }

    const KCalendarCore::Recurrence *recurrence = incidence->recurrence();
    if (!recurrence)
    {
        return rule;
    }

    rule.repeats = true;
    rule.interval = qMax(1, recurrence->frequency());
    rule.frequency = frequencyFromRecurrenceType(recurrence->recurrenceType());
    rule.weekStart =
        recurrence->weekStart() >= 1 && recurrence->weekStart() <= 7 ? recurrence->weekStart() : defaultWeekStart;

    if (rule.frequency == RecurrenceFrequency::Weekly)
    {
        rule.weeklyDays = weekdaysFromBits(recurrence->days());
        if (const KCalendarCore::RecurrenceRule *rrule = recurrence->defaultRRuleConst())
        {
            rule.setPositions = rrule->bySetPos();
        }
    }
    else if (rule.frequency == RecurrenceFrequency::Monthly)
    {
        const QList<int> monthDays = recurrence->monthDays();
        rule.monthlyDays = monthDays;
        if (!monthDays.isEmpty())
        {
            const int day = monthDays.first();
            if (day < 0)
            {
                rule.monthlyPattern = MonthlyRecurrencePattern::DayFromEndOfMonth;
                rule.monthlyDay = qAbs(day);
            }
            else
            {
                rule.monthlyPattern = MonthlyRecurrencePattern::DayOfMonth;
                rule.monthlyDay = day;
            }
        }

        const QList<KCalendarCore::RecurrenceRule::WDayPos> monthPositions = recurrence->monthPositions();
        rule.monthlyPositions = monthlyPositions(monthPositions);
        if (monthPositions.size() == 1)
        {
            const KCalendarCore::RecurrenceRule::WDayPos position = monthPositions.first();
            if (position.day() >= 1 && position.day() <= 7 && position.pos() != 0)
            {
                rule.monthlyPattern = position.pos() < 0 ? MonthlyRecurrencePattern::WeekdayFromEndOfMonth
                                                         : MonthlyRecurrencePattern::WeekdayOfMonth;
                rule.monthlyOrdinal = qAbs(position.pos());
                rule.monthlyWeekday = position.day();
            }
        }

        if (const KCalendarCore::RecurrenceRule *rrule = recurrence->defaultRRuleConst())
        {
            const QList<int> setPositions = rrule->bySetPos();
            if (setPositions.size() == 1 && isWorkdaySet(rrule->byDays()))
            {
                const int position = setPositions.first();
                rule.monthlyPattern = position < 0 ? MonthlyRecurrencePattern::WorkdayFromEndOfMonth
                                                   : MonthlyRecurrencePattern::WorkdayOfMonth;
                rule.monthlyOrdinal = qAbs(position);
            }
        }
    }
    else if (rule.frequency == RecurrenceFrequency::Yearly)
    {
        rule.yearlyMonths = recurrence->yearMonths();
        rule.yearlyDates = recurrence->yearDates();
        rule.yearlyDays = recurrence->yearDays();
        rule.yearlyPositions = monthlyPositions(recurrence->yearPositions(), true);
        if (const KCalendarCore::RecurrenceRule *rrule = recurrence->defaultRRuleConst())
        {
            rule.yearlyPositions = monthlyPositions(rrule->byDays(), true);
            rule.weekNumbers = rrule->byWeekNumbers();
            rule.setPositions = rrule->bySetPos();
        }

        if (rule.yearlyMonths.isEmpty() && rule.yearlyDates.isEmpty() && rule.yearlyDays.isEmpty() &&
            rule.yearlyPositions.isEmpty() && rule.weekNumbers.isEmpty() && rule.setPositions.isEmpty() &&
            incidence->dtStart().date().isValid())
        {
            rule.yearlyMonths = QList<int>{incidence->dtStart().date().month()};
            rule.yearlyDates = QList<int>{incidence->dtStart().date().day()};
        }
    }

    const int duration = recurrence->duration();
    if (duration == 0)
    {
        rule.endMode = RecurrenceEndMode::OnDate;
        const QDate end = recurrence->endDate();
        if (end.isValid())
        {
            rule.endDate = end;
        }
    }
    else if (duration >= 1)
    {
        rule.endMode = RecurrenceEndMode::AfterCount;
        rule.count = duration;
    }
    else
    {
        rule.endMode = RecurrenceEndMode::Never;
    }

    return rule;
}

void setEventRecurrenceRule(const KCalendarCore::Event::Ptr &event, const RecurrenceRule &rule)
{
    if (event.isNull())
    {
        return;
    }

    applyRecurrenceRule(event->recurrence(), event->dtStart(), event->allDay(), rule);
}

void setTodoRecurrenceRule(const KCalendarCore::Todo::Ptr &todo, const RecurrenceRule &rule)
{
    if (todo.isNull())
    {
        return;
    }

    QDateTime recurrenceStart = todo->hasDueDate() ? todo->dtDue(true) : todo->dtStart(true);
    if (!recurrenceStart.isValid())
    {
        recurrenceStart = QDateTime(QDate::currentDate(), QTime(9, 0));
    }
    applyRecurrenceRule(todo->recurrence(), recurrenceStart, todo->allDay(), rule);
}

QDate date(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? QDate() : event->dtStart().date();
}

QString dateString(const KCalendarCore::Event::Ptr &event)
{
    return date(event).toString();
}

void setDate(const KCalendarCore::Event::Ptr &event, const QDate &date)
{
    if (event.isNull() || !date.isValid())
    {
        return;
    }

    if (event->allDay())
    {
        const QDateTime oldStart = event->dtStart();
        const QDateTime oldEnd = event->dtEnd().isValid() ? event->dtEnd() : oldStart.addDays(1);
        const QDate oldStartDate = oldStart.date();
        const QDate oldEndDate = oldEnd.date();
        const int durationDays =
            oldStartDate.isValid() && oldEndDate.isValid() ? qMax(1, oldStartDate.daysTo(oldEndDate)) : 1;
        event->setDtStart(allDayDateTime(date, oldStart));
        event->setDtEnd(allDayDateTime(date.addDays(durationDays), oldStart));
        return;
    }

    const QDateTime oldStart = event->dtStart();
    const QDateTime oldEnd = event->dtEnd().isValid() ? event->dtEnd() : oldStart;
    const QDateTime displayStart = displayDateTime(oldStart);
    const QDateTime displayEnd = displayDateTime(oldEnd);
    const QTime start = displayStart.time().isValid() ? displayStart.time() : QTime(0, 0);
    const QTime end = displayEnd.time().isValid() ? displayEnd.time() : QTime(0, 0);
    const int endDayOffset = displayStart.date().isValid() && displayEnd.date().isValid()
                                 ? displayStart.date().daysTo(displayEnd.date())
                                 : 0;
    event->setDtStart(editedDateTime(date, start, oldStart));
    event->setDtEnd(editedDateTime(date.addDays(endDayOffset), end, oldEnd));
}

QTime startTime(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? QTime() : event->dtStart().time();
}

QString startTimeString(const KCalendarCore::Event::Ptr &event)
{
    return startTime(event).toString();
}

void setStartTime(const KCalendarCore::Event::Ptr &event, const QTime &startTime)
{
    if (event.isNull() || event->allDay())
    {
        return;
    }

    const QDateTime oldStart = event->dtStart();
    const QDate date =
        displayDateTime(oldStart).date().isValid() ? displayDateTime(oldStart).date() : QDate::currentDate();
    event->setDtStart(editedDateTime(date, startTime, oldStart));
}

QTime endTime(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull())
    {
        return {};
    }
    const QDateTime end = event->dtEnd().isValid() ? event->dtEnd() : event->dtStart();
    return end.time();
}

QString endTimeString(const KCalendarCore::Event::Ptr &event)
{
    return endTime(event).toString();
}

void setEndTime(const KCalendarCore::Event::Ptr &event, const QTime &endTime)
{
    if (event.isNull() || event->allDay())
    {
        return;
    }

    const QDateTime oldEnd = event->dtEnd().isValid() ? event->dtEnd() : event->dtStart();
    const QDate date = displayDateTime(oldEnd).date().isValid()             ? displayDateTime(oldEnd).date()
                       : displayDateTime(event->dtStart()).date().isValid() ? displayDateTime(event->dtStart()).date()
                                                                            : QDate::currentDate();
    event->setDtEnd(editedDateTime(date, endTime, oldEnd));
}

int isFullDay(const KCalendarCore::Event::Ptr &event)
{
    return !event.isNull() && event->allDay() ? 1 : 0;
}

void setFullDay(const KCalendarCore::Event::Ptr &event, int isFullDay)
{
    if (event.isNull())
    {
        return;
    }

    const bool wasFullDay = event->allDay();
    const QDateTime oldStart = event->dtStart();
    const QDateTime displayStart = displayDateTime(oldStart);
    const QDate date = wasFullDay && oldStart.date().isValid() ? oldStart.date()
                       : displayStart.date().isValid()         ? displayStart.date()
                                                               : QDate::currentDate();
    if (isFullDay == 1)
    {
        const int durationDays = allDayDurationDays(oldStart, event->dtEnd(), wasFullDay);
        event->setAllDay(true);
        event->setDtStart(allDayDateTime(date, oldStart));
        event->setDtEnd(allDayDateTime(date.addDays(durationDays), oldStart));
    }
    else
    {
        event->setAllDay(false);
        if (wasFullDay)
        {
            event->setDtStart(editedDateTime(date, QTime(0, 0), oldStart));
            event->setDtEnd(editedDateTime(date, QTime(0, 0), oldStart));
            return;
        }
        if (!event->dtEnd().isValid())
        {
            event->setDtEnd(event->dtStart());
        }
    }
}

} // namespace CalendarUtils
