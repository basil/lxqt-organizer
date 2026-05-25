#ifndef APPOINTMENTCOMMANDS_H
#define APPOINTMENTCOMMANDS_H

#include "calendareditordata.h"

#include <QDateTime>
#include <QList>
#include <QString>

struct AppointmentImportData
{
    EventFields appointment;
    QString uid;
    QDateTime recurrenceId;
    bool thisAndFuture = false;
    QList<QDate> exDates;
    QList<QDateTime> exDateTimes;
};

#endif // APPOINTMENTCOMMANDS_H
