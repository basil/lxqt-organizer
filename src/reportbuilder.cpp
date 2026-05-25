#include "reportbuilder.h"

#include <KContacts/Addressee>

#include "appointmentreader.h"
#include "calendarutils.h"
#include "contactservice.h"
#include "taskservice.h"

#include <QTimeZone>

#include <algorithm>

namespace {

constexpr int MaxEarlyWarningDays = 15;

QString valueOrFallback(const QString &value, const QString &fallback)
{
    const QString trimmed = value.trimmed();
    return trimmed.isEmpty() ? fallback : trimmed;
}

QString collectionName(const QList<Collection> &collections, const QString &collectionId)
{
    for (const Collection &collection : collections)
    {
        if (collection.id == collectionId)
        {
            return collection.displayName;
        }
    }
    return collectionId;
}

QString dateText(const QDate &date, const QLocale &locale)
{
    return locale.toString(date, QLocale::ShortFormat);
}

QString timeText(const QTime &time, const QLocale &locale)
{
    return time.isValid() ? locale.toString(time, QLocale::ShortFormat) : QString();
}

QDate anniversaryInYear(const QDate &date, int year)
{
    const int day = qMin(date.day(), QDate(year, date.month(), 1).daysInMonth());
    return QDate(year, date.month(), day);
}

bool scheduleEntryLessThan(const ReportBuilder::ScheduleEntry &first, const ReportBuilder::ScheduleEntry &second)
{
    if (first.date != second.date)
    {
        return first.date < second.date;
    }
    if (first.allDay != second.allDay)
    {
        return first.allDay;
    }
    if (first.time != second.time)
    {
        return first.time < second.time;
    }
    return first.values.value(2).localeAwareCompare(second.values.value(2)) < 0;
}

} // namespace

PrintListingRequest ReportBuilder::contactsPrintRequest(QList<ContactSnapshot> contacts,
                                                        const QSet<QString> &hiddenCollectionIds,
                                                        const QList<Collection> &addressBookCollections,
                                                        const QLocale &locale,
                                                        const QString &title)
{
    PrintListingRequest request;
    request.title = title.isEmpty() ? tr("Contacts") : title;
    request.locale = locale;
    request.headers = {tr("First Name"), tr("Last Name"), tr("Email"), tr("Phone"), tr("Birthday"), tr("Collection")};

    std::sort(contacts.begin(), contacts.end(), [](const ContactSnapshot &first, const ContactSnapshot &second) {
        const ContactDisplaySnapshot firstDisplay = CalendarSnapshot::contactDisplaySnapshot(first);
        const ContactDisplaySnapshot secondDisplay = CalendarSnapshot::contactDisplaySnapshot(second);
        const int family = firstDisplay.familyName.localeAwareCompare(secondDisplay.familyName);
        if (family != 0)
        {
            return family < 0;
        }
        return firstDisplay.givenName.localeAwareCompare(secondDisplay.givenName) < 0;
    });

    for (const ContactSnapshot &contact : contacts)
    {
        if (hiddenCollectionIds.contains(contact.storage.collectionId))
        {
            continue;
        }
        const ContactDisplaySnapshot display = CalendarSnapshot::contactDisplaySnapshot(
            contact,
            {contact.storage.collectionId,
             collectionName(addressBookCollections, contact.storage.collectionId),
             {},
             false});
        request.rows.append(
            {display.givenName,
             display.familyName,
             display.preferredEmail,
             display.phoneNumber,
             display.birthday.isValid() ? locale.toString(display.birthday, QLocale::ShortFormat) : QString(),
             display.collection.displayName});
    }

    return request;
}

PrintListingRequest
ReportBuilder::contactsPrintRequest(const ContactService &contactService, const QLocale &locale, const QString &title)
{
    return contactsPrintRequest(
        contactService.contactSnapshots(), QSet<QString>(), contactService.addressBookCollections(), locale, title);
}

QList<QString> ReportBuilder::upcomingBirthdayRows(const QList<ContactSnapshot> &contacts,
                                                   const QDate &startDate,
                                                   const QLocale &locale)
{
    const QDate endDate = startDate.addDays(7);
    QList<QPair<QDate, QString>> birthdays;
    for (const ContactSnapshot &contact : contacts)
    {
        const QDate born = contact.addressee().birthday().date();
        if (!born.isValid())
        {
            continue;
        }
        QDate nextBirthday = anniversaryInYear(born, startDate.year());
        if (nextBirthday < startDate)
        {
            nextBirthday = anniversaryInYear(born, startDate.year() + 1);
        }
        if (nextBirthday >= startDate && nextBirthday <= endDate)
        {
            birthdays.append({nextBirthday,
                              QStringLiteral("%1 %2 (%3)")
                                  .arg(contact.addressee().givenName(),
                                       contact.addressee().familyName(),
                                       locale.toString(nextBirthday, QLocale::ShortFormat))});
        }
    }

    std::sort(birthdays.begin(), birthdays.end(), [](const auto &first, const auto &second) {
        return first.first < second.first;
    });

    QList<QString> rows;
    for (const auto &birthday : birthdays)
    {
        rows.append(birthday.second);
    }
    return rows;
}

PrintListingRequest ReportBuilder::birthdaysPrintRequest(const QList<QString> &birthdays,
                                                         const QLocale &locale,
                                                         const QString &title,
                                                         const QString &birthdayHeader)
{
    PrintListingRequest request;
    request.title = title.isEmpty() ? tr("Upcoming Birthdays (Next Seven Days)") : title;
    request.locale = locale;
    request.headers = {birthdayHeader.isEmpty() ? tr("Birthday") : birthdayHeader};

    for (const QString &birthday : birthdays)
    {
        request.rows.append({birthday});
    }
    return request;
}

PrintListingRequest ReportBuilder::birthdaysPrintRequest(const QList<ContactSnapshot> &contacts,
                                                         const QDate &startDate,
                                                         const QLocale &locale,
                                                         const QString &title,
                                                         const QString &birthdayHeader)
{
    return birthdaysPrintRequest(upcomingBirthdayRows(contacts, startDate, locale), locale, title, birthdayHeader);
}

ReportBuilder::ScheduleWindow
ReportBuilder::scheduleWindow(const QDate &startDate, ScheduleRange range, const QLocale &locale)
{
    return ScheduleReportRange::windowForRange(startDate, range, locale);
}

QString
ReportBuilder::scheduleTitle(const ScheduleWindow &window, const QLocale &locale, const QString &allDatesCollectionName)
{
    return ScheduleReportRange::titleForWindow(
        window,
        locale,
        {tr("Items from %1"),
         tr("Items for %1"),
         tr("Items from %1 to %2"),
         allDatesCollectionName.isEmpty() ? tr("all calendars") : allDatesCollectionName});
}

QList<ReportBuilder::ScheduleEntry> ReportBuilder::scheduleEntries(const AppointmentReader &appointmentReader,
                                                                   const TaskService &taskService,
                                                                   const QList<Collection> &calendarCollections,
                                                                   const ScheduleWindow &window,
                                                                   const QString &collectionId,
                                                                   const QLocale &locale)
{
    const QDate searchEnd = window.allDates ? window.end : window.end.addDays(MaxEarlyWarningDays);
    return scheduleEntries(appointmentReader.appointmentOccurrencesInDateRange(window.start, searchEnd),
                           taskService.taskSnapshots(),
                           calendarCollections,
                           window,
                           collectionId,
                           locale);
}

QList<ReportBuilder::ScheduleEntry> ReportBuilder::scheduleEntries(const QList<AppointmentOccurrence> &appointments,
                                                                   const QList<TaskSnapshot> &tasks,
                                                                   const QList<Collection> &calendarCollections,
                                                                   const ScheduleWindow &window,
                                                                   const QString &collectionId,
                                                                   const QLocale &locale)
{
    QList<ScheduleEntry> entries;

    for (const AppointmentOccurrence &appointment : appointments)
    {
        if (!collectionId.isEmpty() && appointment.ref.storage.collectionId != collectionId)
        {
            continue;
        }
        const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
        const int earlyWarningDays = display.earlyWarningDays;
        const QDate date = appointment.start.date();
        if (!ScheduleReportRange::containsWithEarlyWarning(date, window, earlyWarningDays))
        {
            continue;
        }

        QString detail = display.location.trimmed();
        const QString description = display.description.trimmed();
        if (!description.isEmpty())
        {
            if (!detail.isEmpty())
            {
                detail.append(QStringLiteral(" - "));
            }
            detail.append(description);
        }

        const bool allDay = display.allDay;
        const QTime time = appointment.start.time();
        const QString summary = display.summary;
        entries.append(
            {date,
             time,
             allDay,
             {dateText(date, locale),
              allDay ? tr("All day") : timeText(time, locale),
              QStringLiteral("%1: %2").arg(tr("Appointment"), valueOrFallback(summary, tr("Untitled appointment"))),
              detail,
              collectionName(calendarCollections, appointment.ref.storage.collectionId)}});
    }

    for (const TaskSnapshot &task : tasks)
    {
        if (task.todo.isNull() || !task.todo->hasDueDate())
        {
            continue;
        }
        if (!collectionId.isEmpty() && task.storage.collectionId != collectionId)
        {
            continue;
        }

        const int earlyWarningDays = CalendarSnapshot::taskDisplaySnapshot(task).earlyWarningDays;
        const QTime dueTime = task.todo->dtDue(true).time();
        const auto addTaskEntry = [&](const QDate &date) {
            if (!ScheduleReportRange::containsWithEarlyWarning(date, window, earlyWarningDays))
            {
                return;
            }

            entries.append({date,
                            dueTime,
                            false,
                            {dateText(date, locale),
                             timeText(dueTime, locale),
                             QStringLiteral("%1: %2").arg(task.todo->isCompleted() ? tr("Completed Task") : tr("Task"),
                                                          valueOrFallback(task.todo->summary(), tr("Untitled task"))),
                             task.todo->description().trimmed(),
                             collectionName(calendarCollections, task.storage.collectionId)}});
        };

        if (task.todo->recurs())
        {
            const QDate searchEnd = window.allDates ? window.end : window.end.addDays(earlyWarningDays);
            for (QDate date = window.start; date.isValid() && date <= searchEnd; date = date.addDays(1))
            {
                if (task.todo->recursOn(date, QTimeZone::systemTimeZone()))
                {
                    addTaskEntry(date);
                }
            }
        }
        else
        {
            addTaskEntry(task.todo->dtDue().date());
        }
    }

    std::sort(entries.begin(), entries.end(), scheduleEntryLessThan);
    return entries;
}

PrintListingRequest
ReportBuilder::schedulePrintRequest(const QList<ScheduleEntry> &entries, const QString &title, const QLocale &locale)
{
    PrintListingRequest request;
    request.title = title;
    request.locale = locale;
    request.headers = {tr("Date"), tr("Time"), tr("Item"), tr("Location / Notes"), tr("Calendar")};

    for (const ScheduleEntry &entry : entries)
    {
        request.rows.append(entry.values);
    }
    return request;
}

PrintListingRequest ReportBuilder::schedulePrintRequest(const AppointmentReader &appointmentReader,
                                                        const TaskService &taskService,
                                                        const QList<Collection> &calendarCollections,
                                                        const ScheduleWindow &window,
                                                        const QString &collectionId,
                                                        const QLocale &locale,
                                                        const QString &allDatesCollectionName)
{
    return schedulePrintRequest(
        scheduleEntries(appointmentReader, taskService, calendarCollections, window, collectionId, locale),
        scheduleTitle(window, locale, allDatesCollectionName),
        locale);
}

PrintListingRequest ReportBuilder::schedulePrintRequest(const AppointmentReader &appointmentReader,
                                                        const TaskService &taskService,
                                                        const QList<Collection> &calendarCollections,
                                                        const QDate &startDate,
                                                        const QString &rangeName,
                                                        const QLocale &locale,
                                                        const QString &allDatesCollectionName)
{
    return schedulePrintRequest(appointmentReader,
                                taskService,
                                calendarCollections,
                                ScheduleReportRange::windowForRange(startDate, rangeName, locale),
                                QString(),
                                locale,
                                allDatesCollectionName);
}
