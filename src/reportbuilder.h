#ifndef REPORTBUILDER_H
#define REPORTBUILDER_H

#include "calendarsnapshot.h"
#include "collectiontypes.h"
#include "contactsnapshot.h"
#include "printrenderer.h"
#include "schedulereportrange.h"

#include <QCoreApplication>
#include <QDate>
#include <QList>
#include <QLocale>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTime>

class AppointmentReader;
class ContactService;
class TaskService;

class ReportBuilder
{
    Q_DECLARE_TR_FUNCTIONS(ReportBuilder)

public:
    using ScheduleRange = ScheduleReportRange::Range;
    using ScheduleWindow = ScheduleReportRange::Window;

    struct ScheduleEntry
    {
        QDate date;
        QTime time;
        bool allDay = false;
        QStringList values;
    };

    static PrintListingRequest contactsPrintRequest(QList<ContactSnapshot> contacts,
                                                    const QSet<QString> &hiddenCollectionIds,
                                                    const QList<Collection> &addressBookCollections,
                                                    const QLocale &locale,
                                                    const QString &title = QString());
    static PrintListingRequest
    contactsPrintRequest(const ContactService &contactService, const QLocale &locale, const QString &title = QString());

    static QList<QString>
    upcomingBirthdayRows(const QList<ContactSnapshot> &contacts, const QDate &startDate, const QLocale &locale);
    static PrintListingRequest birthdaysPrintRequest(const QList<QString> &birthdays,
                                                     const QLocale &locale,
                                                     const QString &title = QString(),
                                                     const QString &birthdayHeader = QString());
    static PrintListingRequest birthdaysPrintRequest(const QList<ContactSnapshot> &contacts,
                                                     const QDate &startDate,
                                                     const QLocale &locale,
                                                     const QString &title = QString(),
                                                     const QString &birthdayHeader = QString());

    static ScheduleWindow scheduleWindow(const QDate &startDate, ScheduleRange range, const QLocale &locale);
    static QString scheduleTitle(const ScheduleWindow &window,
                                 const QLocale &locale,
                                 const QString &allDatesCollectionName = QString());
    static QList<ScheduleEntry> scheduleEntries(const AppointmentReader &appointmentReader,
                                                const TaskService &taskService,
                                                const QList<Collection> &calendarCollections,
                                                const ScheduleWindow &window,
                                                const QString &collectionId,
                                                const QLocale &locale);
    static QList<ScheduleEntry> scheduleEntries(const QList<AppointmentOccurrence> &appointments,
                                                const QList<TaskSnapshot> &tasks,
                                                const QList<Collection> &calendarCollections,
                                                const ScheduleWindow &window,
                                                const QString &collectionId,
                                                const QLocale &locale);
    static PrintListingRequest
    schedulePrintRequest(const QList<ScheduleEntry> &entries, const QString &title, const QLocale &locale);
    static PrintListingRequest schedulePrintRequest(const AppointmentReader &appointmentReader,
                                                    const TaskService &taskService,
                                                    const QList<Collection> &calendarCollections,
                                                    const ScheduleWindow &window,
                                                    const QString &collectionId,
                                                    const QLocale &locale,
                                                    const QString &allDatesCollectionName = QString());
    static PrintListingRequest schedulePrintRequest(const AppointmentReader &appointmentReader,
                                                    const TaskService &taskService,
                                                    const QList<Collection> &calendarCollections,
                                                    const QDate &startDate,
                                                    const QString &rangeName,
                                                    const QLocale &locale,
                                                    const QString &allDatesCollectionName = QString());
};

#endif // REPORTBUILDER_H
