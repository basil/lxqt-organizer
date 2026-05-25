#include "schedulereportrange.h"

namespace {

ScheduleReportRange::Window fixedDayWindow(const QDate &startDate, int dayCount)
{
    ScheduleReportRange::Window window;
    window.start = startDate;
    window.end = dayCount > 1 ? startDate.addDays(dayCount - 1) : startDate;
    return window;
}

} // namespace

ScheduleReportRange::Window
ScheduleReportRange::windowForRange(const QDate &startDate, Range range, const QLocale &locale)
{
    Window window = fixedDayWindow(startDate, 1);

    switch (range)
    {
    case Range::OneDay:
        break;
    case Range::SevenDays:
        window = fixedDayWindow(startDate, 7);
        break;
    case Range::TenDays:
        window = fixedDayWindow(startDate, 10);
        break;
    case Range::ThirtyDays:
        window = fixedDayWindow(startDate, 30);
        break;
    case Range::Week: {
        const int offset = (startDate.dayOfWeek() - locale.firstDayOfWeek() + 7) % 7;
        window.start = startDate.addDays(-offset);
        window.end = window.start.addDays(6);
        break;
    }
    case Range::Month:
        window.start = QDate(startDate.year(), startDate.month(), 1);
        window.end = window.start.addMonths(1).addDays(-1);
        break;
    case Range::Year:
        window.start = QDate(startDate.year(), 1, 1);
        window.end = QDate(startDate.year(), 12, 31);
        break;
    case Range::Calendar:
        window.allDates = true;
        window.start = startDate.addYears(-100);
        window.end = startDate.addYears(100);
        break;
    }

    return window;
}

ScheduleReportRange::Window
ScheduleReportRange::windowForRange(const QDate &startDate, const QString &rangeName, const QLocale &locale)
{
    const QString range = rangeName.toLower();
    bool ok = false;
    const int dayCount = range.toInt(&ok);
    if (ok && dayCount > 0)
    {
        return fixedDayWindow(startDate, dayCount);
    }

    if (range == QLatin1String("one"))
    {
        return windowForRange(startDate, Range::OneDay, locale);
    }
    if (range == QLatin1String("seven"))
    {
        return windowForRange(startDate, Range::SevenDays, locale);
    }
    if (range == QLatin1String("ten"))
    {
        return windowForRange(startDate, Range::TenDays, locale);
    }
    if (range == QLatin1String("thirty"))
    {
        return windowForRange(startDate, Range::ThirtyDays, locale);
    }
    if (range == QLatin1String("week"))
    {
        return windowForRange(startDate, Range::Week, locale);
    }
    if (range == QLatin1String("month"))
    {
        return windowForRange(startDate, Range::Month, locale);
    }
    if (range == QLatin1String("year"))
    {
        return windowForRange(startDate, Range::Year, locale);
    }
    if (range == QLatin1String("calendar"))
    {
        return windowForRange(startDate, Range::Calendar, locale);
    }

    return windowForRange(startDate, Range::OneDay, locale);
}

bool ScheduleReportRange::containsWithEarlyWarning(const QDate &date, const Window &window, int earlyWarningDays)
{
    if (!date.isValid())
    {
        return false;
    }
    if (window.allDates)
    {
        return true;
    }
    return date >= window.start && date <= window.end.addDays(earlyWarningDays);
}

QString ScheduleReportRange::titleForWindow(const Window &window, const QLocale &locale, const TitleFormat &format)
{
    if (window.allDates)
    {
        return format.allDates.arg(format.allDatesSubject);
    }
    if (window.start == window.end)
    {
        return format.oneDay.arg(locale.toString(window.start, QLocale::LongFormat));
    }
    return format.dateRange.arg(locale.toString(window.start, QLocale::LongFormat),
                                locale.toString(window.end, QLocale::LongFormat));
}
