#ifndef REMINDERWINDOW_H
#define REMINDERWINDOW_H

#include "calendarsnapshot.h"

#include <QDateTime>
#include <QDialog>
#include <QLocale>

class QLabel;
class QTextEdit;

namespace Ui {
class ReminderWindow;
}

class ReminderWindow : public QDialog
{
    Q_OBJECT

public:
    explicit ReminderWindow(const AppointmentOccurrence &appointment,
                            const QDateTime &appointmentStart,
                            const QLocale &locale,
                            QWidget *parent = nullptr);
    ~ReminderWindow();

Q_SIGNALS:
    void noMoreAlarmsRequested();

private:
    void updateCountdown();
    QString appointmentSummary() const;

    AppointmentOccurrence m_appointment;
    QDateTime m_appointmentStart;
    QLocale m_locale;
    Ui::ReminderWindow *ui = nullptr;
};

#endif // REMINDERWINDOW_H
