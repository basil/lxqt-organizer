#include "appointmentxml.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>

#include "calendareditordata.h"
#include "calendareditormapper.h"
#include "calendarutils.h"

#include <QDateTime>
#include <QStringList>

#include <KCalendarCore/Recurrence>

#include <algorithm>

namespace {

QString integerListAttribute(const QList<int> &values)
{
    QStringList strings;
    for (int value : values)
    {
        const QString stringValue = QString::number(value);
        if (!strings.contains(stringValue))
        {
            strings.append(stringValue);
        }
    }
    return strings.join(QLatin1Char(','));
}

QString monthlyPositionsAttribute(const QList<CalendarUtils::MonthlyPosition> &positions)
{
    QStringList values;
    for (const CalendarUtils::MonthlyPosition &position : positions)
    {
        const QString value = QStringLiteral("%1:%2").arg(position.ordinal).arg(position.weekday);
        if (!values.contains(value))
        {
            values.append(value);
        }
    }
    return values.join(QLatin1Char(','));
}

QList<int> integerListFromAttribute(const QString &attribute)
{
    QList<int> values;
    const QStringList parts = attribute.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        bool ok = false;
        const int value = part.trimmed().toInt(&ok);
        if (ok && !values.contains(value))
        {
            values.append(value);
        }
    }
    std::sort(values.begin(), values.end());
    return values;
}

QList<CalendarUtils::MonthlyPosition> monthlyPositionsFromAttribute(const QString &attribute,
                                                                    bool allowZeroOrdinal = false)
{
    QList<CalendarUtils::MonthlyPosition> positions;
    const QStringList parts = attribute.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        const QStringList values = part.split(QLatin1Char(':'));
        if (values.size() != 2)
        {
            continue;
        }

        bool ordinalOk = false;
        bool weekdayOk = false;
        const int ordinal = values.at(0).trimmed().toInt(&ordinalOk);
        const int weekday = values.at(1).trimmed().toInt(&weekdayOk);
        const CalendarUtils::MonthlyPosition position{ordinal, weekday};
        if (ordinalOk && weekdayOk && (allowZeroOrdinal || ordinal != 0) && weekday >= 1 && weekday <= 7 &&
            !positions.contains(position))
        {
            positions.append(position);
        }
    }
    return positions;
}

QString dateListAttribute(const QList<QDate> &dates)
{
    QStringList values;
    for (const QDate &date : dates)
    {
        if (date.isValid())
        {
            values.append(date.toString(Qt::ISODate));
        }
    }
    return values.join(QLatin1Char(','));
}

QString dateTimeListAttribute(const QList<QDateTime> &dateTimes)
{
    QStringList values;
    for (const QDateTime &dateTime : dateTimes)
    {
        if (dateTime.isValid())
        {
            values.append(dateTime.toString(Qt::ISODateWithMs));
        }
    }
    return values.join(QLatin1Char(','));
}

QDateTime dateTimeFromAttribute(const QString &attribute)
{
    QDateTime dateTime = QDateTime::fromString(attribute, Qt::ISODateWithMs);
    if (!dateTime.isValid())
    {
        dateTime = QDateTime::fromString(attribute, Qt::ISODate);
    }
    return dateTime;
}

QList<QDate> dateListFromAttribute(const QString &attribute)
{
    QList<QDate> dates;
    const QStringList parts = attribute.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        const QDate date = CalendarUtils::parseDate(part.trimmed());
        if (date.isValid() && !dates.contains(date))
        {
            dates.append(date);
        }
    }
    return dates;
}

QList<QDateTime> dateTimeListFromAttribute(const QString &attribute)
{
    QList<QDateTime> dateTimes;
    const QStringList parts = attribute.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        const QDateTime dateTime = dateTimeFromAttribute(part.trimmed());
        if (dateTime.isValid() && !dateTimes.contains(dateTime))
        {
            dateTimes.append(dateTime);
        }
    }
    return dateTimes;
}

void setRecurrenceAttributes(QDomElement &element, const CalendarUtils::RecurrenceRule &rule)
{
    element.setAttribute(QStringLiteral("RecurrenceRepeats"), rule.repeats ? 1 : 0);
    if (!rule.repeats)
    {
        return;
    }

    element.setAttribute(QStringLiteral("RecurrenceFrequency"), static_cast<int>(rule.frequency));
    element.setAttribute(QStringLiteral("RecurrenceInterval"), rule.interval);
    element.setAttribute(QStringLiteral("RecurrenceEndMode"), static_cast<int>(rule.endMode));
    element.setAttribute(QStringLiteral("RecurrenceCount"), rule.count);
    element.setAttribute(QStringLiteral("RecurrenceEndDate"), rule.endDate.toString(Qt::ISODate));
    element.setAttribute(QStringLiteral("RecurrenceWeekStart"), rule.weekStart);
    element.setAttribute(QStringLiteral("RecurrenceWeeklyDays"), integerListAttribute(rule.weeklyDays));
    element.setAttribute(QStringLiteral("RecurrenceMonthlyPattern"), static_cast<int>(rule.monthlyPattern));
    element.setAttribute(QStringLiteral("RecurrenceMonthlyDay"), rule.monthlyDay);
    element.setAttribute(QStringLiteral("RecurrenceMonthlyOrdinal"), rule.monthlyOrdinal);
    element.setAttribute(QStringLiteral("RecurrenceMonthlyWeekday"), rule.monthlyWeekday);
    element.setAttribute(QStringLiteral("RecurrenceMonthlyDays"), integerListAttribute(rule.monthlyDays));
    element.setAttribute(QStringLiteral("RecurrenceMonthlyPositions"),
                         monthlyPositionsAttribute(rule.monthlyPositions));
    element.setAttribute(QStringLiteral("RecurrenceYearlyMonths"), integerListAttribute(rule.yearlyMonths));
    element.setAttribute(QStringLiteral("RecurrenceYearlyDates"), integerListAttribute(rule.yearlyDates));
    element.setAttribute(QStringLiteral("RecurrenceYearlyDays"), integerListAttribute(rule.yearlyDays));
    element.setAttribute(QStringLiteral("RecurrenceYearlyPositions"), monthlyPositionsAttribute(rule.yearlyPositions));
    element.setAttribute(QStringLiteral("RecurrenceWeekNumbers"), integerListAttribute(rule.weekNumbers));
    element.setAttribute(QStringLiteral("RecurrenceSetPositions"), integerListAttribute(rule.setPositions));
}

CalendarUtils::RecurrenceRule
recurrenceRuleFromAttributes(const QDomElement &element, const QDate &appointmentDate, int defaultWeekStart)
{
    CalendarUtils::RecurrenceRule rule;
    rule.endDate = appointmentDate.isValid() ? appointmentDate.addMonths(1) : QDate::currentDate().addMonths(1);
    rule.weekStart = defaultWeekStart;
    rule.repeats = element.attribute(QStringLiteral("RecurrenceRepeats")).toInt() == 1;
    if (!rule.repeats)
    {
        return rule;
    }

    rule.frequency = static_cast<CalendarUtils::RecurrenceFrequency>(
        element.attribute(QStringLiteral("RecurrenceFrequency"), QString::number(static_cast<int>(rule.frequency)))
            .toInt());
    rule.interval =
        qMax(1, element.attribute(QStringLiteral("RecurrenceInterval"), QString::number(rule.interval)).toInt());
    rule.endMode = static_cast<CalendarUtils::RecurrenceEndMode>(
        element.attribute(QStringLiteral("RecurrenceEndMode"), QString::number(static_cast<int>(rule.endMode)))
            .toInt());
    rule.count = qMax(1, element.attribute(QStringLiteral("RecurrenceCount"), QString::number(rule.count)).toInt());
    const QDate endDate = CalendarUtils::parseDate(element.attribute(QStringLiteral("RecurrenceEndDate")));
    if (endDate.isValid())
    {
        rule.endDate = endDate;
    }
    rule.weekStart = element.attribute(QStringLiteral("RecurrenceWeekStart"), QString::number(rule.weekStart)).toInt();
    rule.weeklyDays = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceWeeklyDays")));
    rule.monthlyPattern = static_cast<CalendarUtils::MonthlyRecurrencePattern>(
        element
            .attribute(QStringLiteral("RecurrenceMonthlyPattern"),
                       QString::number(static_cast<int>(rule.monthlyPattern)))
            .toInt());
    rule.monthlyDay =
        element.attribute(QStringLiteral("RecurrenceMonthlyDay"), QString::number(rule.monthlyDay)).toInt();
    rule.monthlyOrdinal =
        element.attribute(QStringLiteral("RecurrenceMonthlyOrdinal"), QString::number(rule.monthlyOrdinal)).toInt();
    rule.monthlyWeekday =
        element.attribute(QStringLiteral("RecurrenceMonthlyWeekday"), QString::number(rule.monthlyWeekday)).toInt();
    rule.monthlyDays = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceMonthlyDays")));
    rule.monthlyPositions =
        monthlyPositionsFromAttribute(element.attribute(QStringLiteral("RecurrenceMonthlyPositions")));
    rule.yearlyMonths = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceYearlyMonths")));
    rule.yearlyDates = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceYearlyDates")));
    rule.yearlyDays = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceYearlyDays")));
    rule.yearlyPositions =
        monthlyPositionsFromAttribute(element.attribute(QStringLiteral("RecurrenceYearlyPositions")), true);
    rule.weekNumbers = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceWeekNumbers")));
    rule.setPositions = integerListFromAttribute(element.attribute(QStringLiteral("RecurrenceSetPositions")));
    return rule;
}

AppointmentImportData importDataFromElement(const QDomElement &appointment, int weekStart)
{
    EventFields appointmentData;
    appointmentData.title = appointment.attribute(QStringLiteral("Title"));
    appointmentData.location = appointment.attribute(QStringLiteral("Location"));
    appointmentData.description = appointment.attribute(QStringLiteral("Description"));
    appointmentData.date = CalendarUtils::parseDate(appointment.attribute(QStringLiteral("Date")));
    appointmentData.startTime = CalendarUtils::parseTime(appointment.attribute(QStringLiteral("StartTime")));
    appointmentData.endTime = CalendarUtils::parseTime(appointment.attribute(QStringLiteral("EndTime")));
    appointmentData.allDay = appointment.attribute(QStringLiteral("IsAllDay")).toInt() == 1;
    appointmentData.url = appointment.attribute(QStringLiteral("Url"));
    appointmentData.attachmentUri = appointment.attribute(QStringLiteral("Attachment"));
    appointmentData.timeZoneId = appointment.attribute(QStringLiteral("TimeZone"));
    appointmentData.highlightMode = static_cast<CalendarUtils::HighlightMode>(
        appointment.attribute(QStringLiteral("Highlight"), QStringLiteral("0")).toInt());
    appointmentData.alarmMinutes = integerListFromAttribute(appointment.attribute(QStringLiteral("AlarmMinutes")));
    appointmentData.earlyWarningDays =
        appointment.attribute(QStringLiteral("EarlyWarningDays"), QString::number(appointmentData.earlyWarningDays))
            .toInt();
    appointmentData.priority =
        appointment.attribute(QStringLiteral("Priority"), QString::number(appointmentData.priority)).toInt();
    appointmentData.completed = appointment.attribute(QStringLiteral("Completed")).toInt() == 1;
    appointmentData.recurrenceRule = recurrenceRuleFromAttributes(appointment, appointmentData.date, weekStart);

    AppointmentImportData importData;
    importData.appointment = EventFields(appointmentData);
    importData.uid = appointment.attribute(QStringLiteral("Uid")).trimmed();
    importData.recurrenceId = dateTimeFromAttribute(appointment.attribute(QStringLiteral("RecurrenceId")));
    importData.thisAndFuture = appointment.attribute(QStringLiteral("ThisAndFuture")).toInt() == 1;
    importData.exDates = dateListFromAttribute(appointment.attribute(QStringLiteral("ExDates")));
    importData.exDateTimes = dateTimeListFromAttribute(appointment.attribute(QStringLiteral("ExDateTimes")));
    return importData;
}

} // namespace

namespace AppointmentXml {

QDomDocument exportDocument(const QList<CalendarObject> &calendarItems, int weekStart)
{
    QDomDocument document;
    QDomElement root = document.createElement(QStringLiteral("Appointments"));
    document.appendChild(root);

    for (const CalendarObject &item : calendarItems)
    {
        const KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(item);
        if (calendar.isNull())
        {
            continue;
        }
        for (const KCalendarCore::Event::Ptr &event : calendar->events())
        {
            if (event.isNull())
            {
                continue;
            }

            QDomElement appointment = document.createElement(QStringLiteral("Appointment"));
            appointment.setAttribute(QStringLiteral("Uid"), event->uid());
            appointment.setAttribute(QStringLiteral("Title"), CalendarUtils::summary(event));
            appointment.setAttribute(QStringLiteral("Location"), CalendarUtils::location(event));
            appointment.setAttribute(QStringLiteral("Description"), CalendarUtils::description(event));
            appointment.setAttribute(QStringLiteral("Url"), CalendarUtils::url(event).toString());
            appointment.setAttribute(QStringLiteral("Attachment"), CalendarUtils::attachmentUri(event));
            appointment.setAttribute(QStringLiteral("TimeZone"), CalendarUtils::timeZoneId(event));
            appointment.setAttribute(
                QStringLiteral("Highlight"),
                static_cast<int>(CalendarUtils::highlightMode(event.dynamicCast<KCalendarCore::Incidence>())));
            appointment.setAttribute(QStringLiteral("AlarmMinutes"),
                                     integerListAttribute(CalendarUtils::alarmMinutes(event)));
            appointment.setAttribute(QStringLiteral("EarlyWarningDays"),
                                     CalendarUtils::earlyWarningDays(event.dynamicCast<KCalendarCore::Incidence>()));
            appointment.setAttribute(QStringLiteral("Priority"), event->priority());
            appointment.setAttribute(QStringLiteral("Completed"), CalendarUtils::isEventCompleted(event) ? 1 : 0);
            setRecurrenceAttributes(appointment,
                                    CalendarUtils::recurrenceRule(event.dynamicCast<KCalendarCore::Incidence>(),
                                                                  event->dtStart().date().addMonths(1),
                                                                  weekStart));
            if (event->hasRecurrenceId())
            {
                appointment.setAttribute(QStringLiteral("RecurrenceId"),
                                         event->recurrenceId().toString(Qt::ISODateWithMs));
                appointment.setAttribute(QStringLiteral("ThisAndFuture"), event->thisAndFuture() ? 1 : 0);
            }
            else if (const KCalendarCore::Recurrence *recurrence = event->recurrence())
            {
                appointment.setAttribute(QStringLiteral("ExDates"), dateListAttribute(recurrence->exDates()));
                appointment.setAttribute(QStringLiteral("ExDateTimes"),
                                         dateTimeListAttribute(recurrence->exDateTimes()));
            }
            appointment.setAttribute(QStringLiteral("Date"), CalendarUtils::dateString(event));
            appointment.setAttribute(QStringLiteral("StartTime"), CalendarUtils::startTimeString(event));
            appointment.setAttribute(QStringLiteral("EndTime"), CalendarUtils::endTimeString(event));
            appointment.setAttribute(QStringLiteral("IsAllDay"), QString::number(CalendarUtils::isFullDay(event)));
            root.appendChild(appointment);
        }
    }
    return document;
}

QList<AppointmentImportData> importData(const QDomDocument &document, int weekStart)
{
    QList<AppointmentImportData> importedAppointments;
    const QDomElement root = document.firstChildElement();
    const QDomNodeList appointments = root.elementsByTagName(QStringLiteral("Appointment"));
    for (int i = 0; i < appointments.count(); ++i)
    {
        const QDomNode appointmentNode = appointments.at(i);
        if (appointmentNode.isElement())
        {
            importedAppointments.append(importDataFromElement(appointmentNode.toElement(), weekStart));
        }
    }
    return importedAppointments;
}

} // namespace AppointmentXml
