#ifndef SCHEDULEREPORTRANGE_H
#define SCHEDULEREPORTRANGE_H

#include <QDate>
#include <QLocale>
#include <QString>

class ScheduleReportRange
{
public:
    enum class Range
    {
        OneDay,
        SevenDays,
        TenDays,
        ThirtyDays,
        Week,
        Month,
        Year,
        Calendar
    };

    struct Window
    {
        QDate start;
        QDate end;
        bool allDates = false;
    };

    struct TitleFormat
    {
        QString allDates;
        QString oneDay;
        QString dateRange;
        QString allDatesSubject;
    };

    static Window windowForRange(const QDate &startDate, Range range, const QLocale &locale);
    static Window windowForRange(const QDate &startDate, const QString &rangeName, const QLocale &locale);
    static bool containsWithEarlyWarning(const QDate &date, const Window &window, int earlyWarningDays);
    static QString titleForWindow(const Window &window, const QLocale &locale, const TitleFormat &format);
};

#endif // SCHEDULEREPORTRANGE_H
