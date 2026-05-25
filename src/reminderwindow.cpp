#include "reminderwindow.h"
#include "ui_reminderwindow.h"

#include <QIcon>
#include <QPushButton>
#include <QStyle>
#include <QTimer>

ReminderWindow::ReminderWindow(const AppointmentOccurrence &appointment,
                               const QDateTime &appointmentStart,
                               const QLocale &locale,
                               QWidget *parent)
    : QDialog(parent)
    , m_appointment(appointment)
    , m_appointmentStart(appointmentStart)
    , m_locale(locale)
    , ui(new Ui::ReminderWindow)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::NonModal);
    setWindowIcon(QIcon::fromTheme(QStringLiteral("appointment-soon"),
                                   style()->standardIcon(QStyle::SP_MessageBoxInformation)));

    ui->headerLabel->setText(tr("Appointment from %1 to %2")
                                 .arg(m_locale.toString(m_appointment.start.time(), QLocale::ShortFormat),
                                      m_locale.toString(m_appointment.end.time(), QLocale::ShortFormat)));
    ui->textEdit->setPlainText(appointmentSummary());
    ui->textEdit->setMinimumHeight(qMax(fontMetrics().lineSpacing() * 4, 80));

    connect(ui->snoozeButton, &QPushButton::clicked, this, &QDialog::close);
    connect(ui->noMoreButton, &QPushButton::clicked, this, [this]() {
        Q_EMIT noMoreAlarmsRequested();
        close();
    });

    QTimer *countdownTimer = new QTimer(this);
    connect(countdownTimer, &QTimer::timeout, this, &ReminderWindow::updateCountdown);
    countdownTimer->start(1000);
    updateCountdown();
}

ReminderWindow::~ReminderWindow()
{
    delete ui;
}

void ReminderWindow::updateCountdown()
{
    const qint64 seconds = QDateTime::currentDateTime().secsTo(m_appointmentStart);
    if (seconds <= 0)
    {
        ui->countdownLabel->setText(tr("Late for Appointment"));
        return;
    }

    const int minutes = qMax<qint64>(1, (seconds + 59) / 60);
    ui->countdownLabel->setText(tr("in %n minute(s)", nullptr, minutes));
}

QString ReminderWindow::appointmentSummary() const
{
    QStringList lines;
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(m_appointment);
    const QString summary = display.summary.trimmed();
    const QString location = display.location.trimmed();
    const QString description = display.description.trimmed();

    if (!summary.isEmpty())
    {
        lines.append(summary);
    }
    if (!location.isEmpty())
    {
        lines.append(tr("Location: %1").arg(location));
    }
    if (!description.isEmpty())
    {
        if (!lines.isEmpty())
        {
            lines.append(QString());
        }
        lines.append(description);
    }

    return lines.isEmpty() ? tr("(No title)") : lines.join(QLatin1Char('\n'));
}
