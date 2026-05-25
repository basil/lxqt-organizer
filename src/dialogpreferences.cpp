#include "dialogpreferences.h"
#include "ui_dialogpreferences.h"

#include <QCheckBox>
#include <QSystemTrayIcon>
#include <QTime>
#include <QTimeEdit>

DialogPreferences::DialogPreferences(QWidget *parent, Preferences *thePreferences) :
    QDialog(parent),
    ui(new Ui::DialogPreferences)
{
    ui->setupUi(this);
    SetLableDescriptions();

    const Preferences preferences = thePreferences ? *thePreferences : Preferences();

    ui->spinBoxApplicationFont->setRange(8,38);
    defaultApplicationFontSize = preferences.m_applicationFontSize;
    playAudio = preferences.m_playAudio;
    defaultEarlyWarningDays = preferences.m_defaultEarlyWarningDays;
    defaultAlarmMinutes = preferences.m_defaultAlarmMinutes;
    keepRunningInTray = preferences.m_keepRunningInTray;

    ui->spinBoxApplicationFont->setValue(defaultApplicationFontSize);
    ui->checkBoxPlayAudio->setChecked(playAudio == 1);
    ui->checkBoxKeepRunningInTray->setChecked(keepRunningInTray);
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        ui->checkBoxKeepRunningInTray->setEnabled(false);
        ui->checkBoxKeepRunningInTray->setToolTip(tr("System tray is not available in this session."));
    }
    ui->spinBoxDefaultEarlyWarning->setValue(defaultEarlyWarningDays);
    ui->alarmRulerDefault->setAlarmMinutes(defaultAlarmMinutes);
    ui->timeEditDayViewStart->setTime(QTime(qBound(0, preferences.m_dayViewTimeStart, 23), 0));
    ui->timeEditDayViewFinish->setTime(QTime(qBound(1, preferences.m_dayViewTimeFinish, 24) % 24, 0));
    connect(ui->alarmRulerDefault, &AlarmRulerWidget::alarmMinutesChanged, this, [this] {
        defaultAlarmMinutes = ui->alarmRulerDefault->alarmMinutes();
    });
    connect(ui->checkBoxKeepRunningInTray, &QCheckBox::toggled, this, [this](bool checked) {
        keepRunningInTray = checked;
    });
    connect(ui->timeEditDayViewStart, &QTimeEdit::timeChanged, this, [this](const QTime &time) {
        const int startHour = time.hour();
        if (startHour >= getDayViewTimeFinish()) {
            const int finishHour = startHour + 1;
            ui->timeEditDayViewFinish->setTime(finishHour == 24 ? QTime(0, 0) : QTime(finishHour, 0));
        }
    });
    connect(ui->timeEditDayViewFinish, &QTimeEdit::timeChanged, this, [this](const QTime &time) {
        const int finishHour = time == QTime(0, 0) ? 24 : time.hour();
        if (finishHour <= getDayViewTimeStart()) {
            ui->timeEditDayViewStart->setTime(QTime(qMax(0, finishHour - 1), 0));
        }
    });
}


DialogPreferences::~DialogPreferences()
{
    delete ui;
}




int DialogPreferences::getApplicationFont()
{
    return this->defaultApplicationFontSize;
}

int DialogPreferences::isPlayAudio()
{
    return playAudio;
}

int DialogPreferences::getDefaultEarlyWarningDays()
{
    return defaultEarlyWarningDays;
}

QList<int> DialogPreferences::getDefaultAlarmMinutes()
{
    return defaultAlarmMinutes;
}

bool DialogPreferences::isKeepRunningInTrayEnabled() const
{
    return keepRunningInTray;
}

int DialogPreferences::getDayViewTimeStart() const
{
    return ui->timeEditDayViewStart->time().hour();
}

int DialogPreferences::getDayViewTimeFinish() const
{
    const QTime finish = ui->timeEditDayViewFinish->time();
    return finish == QTime(0, 0) ? 24 : finish.hour();
}

void DialogPreferences::SetLableDescriptions()
{
    setWindowTitle(tr("Preferences"));
    ui->groupBoxDisplay->setTitle(tr("Display"));
    ui->groupBoxBehavior->setTitle(tr("Behavior"));
    ui->groupBoxReminders->setTitle(tr("Alerts"));
    ui->labelFontSize->setText(tr("&Calendar font size:"));
    ui->checkBoxKeepRunningInTray->setText(tr("Keep running in system tray when windows are closed"));
    ui->checkBoxPlayAudio->setText(tr("Play alert sounds"));
    ui->labelDefaultEarlyWarning->setText(tr("Default &early warning:"));
    ui->labelDayViewStart->setText(tr("Day view &starts:"));
    ui->labelDayViewFinish->setText(tr("Day view &ends:"));
    ui->labelDefaultAlarms->setText(tr("Default appointment &alarms:"));
    ui->labelDefaultAlarmsHelp->setText(tr("Applied to new appointments. Drag from the well at the right of the scale to add an alarm; drag an alarm away to remove it."));
}

void DialogPreferences::on_spinBoxApplicationFont_valueChanged(int arg1)
{
    defaultApplicationFontSize=arg1;
}



void DialogPreferences::on_checkBoxPlayAudio_stateChanged(int arg1)
{
    playAudio = arg1 == Qt::Checked ? 1 : 0;
}

void DialogPreferences::on_spinBoxDefaultEarlyWarning_valueChanged(int arg1)
{
    defaultEarlyWarningDays = arg1;
}
