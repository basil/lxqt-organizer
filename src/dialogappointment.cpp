/***************************************************************************
 *   Author Alan Crispin aka. crispina                 *
 *   crispinalan@gmail.com                                                    *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "dialogappointment.h"
#include "ui_dialogappointment.h"

#include <algorithm>

#include <QComboBox>
#include <QDateEdit>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTextEdit>
#include <QTimeEdit>
#include <QToolButton>
#include <QUrl>

namespace {

QList<int> normalizedAlarmMinutes(const QList<int> &alarmMinutes)
{
    QList<int> normalized;
    for (int minute : alarmMinutes) {
        if (minute < 0) {
            continue;
        }
        if (!normalized.contains(minute)) {
            normalized.append(minute);
        }
    }
    std::sort(normalized.begin(), normalized.end());
    return normalized;
}

} // namespace

DialogAppointment::DialogAppointment(QWidget *parent, const State &state)
    : QDialog(parent)
    , m_mode(state.mode)
    , m_allowCollectionChange(state.allowCollectionChange)
    , m_allowRecurrenceEdit(state.allowRecurrenceEdit)
    , m_allowTimeZoneEdit(state.allowTimeZoneEdit)
    , ui(std::make_unique<Ui::DialogAppointment>())
{
    setupUi(state);
    setCollectionOptions(state.collectionOptions,
                         state.currentCollectionIndex);
    setData(state.data);
}

DialogAppointment::~DialogAppointment() = default;

EventFields DialogAppointment::data() const
{
    EventFields value;
    value.title = ui->lineEditTitle->text().trimmed();
    value.location = ui->lineEditLocation->text().trimmed();
    value.description = ui->textEditNotes->toPlainText();
    value.url = ui->lineEditUrl->text().trimmed();
    value.attachmentUri = ui->lineEditAttachment->text().trimmed();
    value.timeZoneId = ui->comboTimeZone->timeZoneId();
    value.collectionId = ui->comboCollection->currentData().toString();
    value.date = ui->dateEditDate->date();
    value.startTime = ui->timeEditStart->time();
    value.endTime = ui->timeEditEnd->time();
    value.allDay = ui->checkBoxAllDay->isChecked();
    value.alarmMinutes = ui->alarmRuler->alarmMinutes();
    value.alarmMinutes = normalizedAlarmMinutes(value.alarmMinutes);
    value.earlyWarningDays = ui->spinBoxEarlyWarning->value();
    value.priority = ui->comboPriority->priority();
    value.completed = ui->checkBoxDone->isChecked();
    value.highlightMode = ui->comboHighlight->mode();
    value.recurrenceRule = ui->recurrenceEditor->rule();
    return value;
}

void DialogAppointment::setCollectionOptions(const QList<QPair<QString, QString>> &collections,
                                             int currentIndex)
{
    const QSignalBlocker blocker(ui->comboCollection);
    ui->comboCollection->clear();
    for (const QPair<QString, QString> &collection : collections) {
        ui->comboCollection->addItem(collection.first, collection.second);
    }
    if (currentIndex >= 0 && currentIndex < ui->comboCollection->count()) {
        ui->comboCollection->setCurrentIndex(currentIndex);
    }
    ui->comboCollection->setEnabled(m_allowCollectionChange && ui->comboCollection->count() > 1);
}

void DialogAppointment::accept()
{
    const EventFields value = data();
    const QString error = value.validationError();
    if (!error.isEmpty()) {
        QMessageBox::information(this, tr("Empty Details"), error);
        return;
    }
    QDialog::accept();
}

void DialogAppointment::setupUi(const State &state)
{
    ui->setupUi(this);
    setWindowTitle(m_mode == Mode::Edit ? tr("Edit Appointment") : tr("Appointment"));
    ui->dateEditDate->setLocale(state.locale);
    ui->recurrenceEditor->setWeekStart(static_cast<int>(state.locale.firstDayOfWeek()));

    connect(ui->checkBoxAllDay, &QCheckBox::toggled, this, &DialogAppointment::updateAllDayState);
    connect(ui->dateEditDate, &QDateEdit::dateChanged, ui->recurrenceEditor, &RecurrenceEditor::setAnchorDate);
    connect(ui->toolButtonAttachment, &QToolButton::clicked, this, &DialogAppointment::browseAttachment);
}

void DialogAppointment::setData(const EventFields &data)
{
    ui->lineEditTitle->setText(data.title);
    ui->lineEditLocation->setText(data.location);
    ui->textEditNotes->setText(data.description);
    ui->lineEditUrl->setText(data.url);
    ui->lineEditAttachment->setText(data.attachmentUri);
    ui->comboHighlight->setMode(data.highlightMode);
    ui->spinBoxEarlyWarning->setValue(data.earlyWarningDays);
    ui->comboPriority->setPriority(data.priority);
    ui->checkBoxDone->setChecked(data.completed);
    ui->dateEditDate->setDate(data.date.isValid() ? data.date : QDate::currentDate());
    ui->recurrenceEditor->setAnchorDate(ui->dateEditDate->date());
    ui->timeEditStart->setTime(data.startTime.isValid() ? data.startTime : QTime::currentTime());
    ui->timeEditEnd->setTime(data.endTime.isValid() ? data.endTime : ui->timeEditStart->time());
    ui->checkBoxAllDay->setChecked(data.allDay);
    ui->comboTimeZone->setTimeZoneId(data.timeZoneId);
    ui->comboTimeZone->setEnabled(m_allowTimeZoneEdit);
    ui->labelTimeZone->setEnabled(m_allowTimeZoneEdit);
    ui->alarmRuler->setAlarmMinutes(normalizedAlarmMinutes(data.alarmMinutes));

    const int collectionIndex = ui->comboCollection->findData(data.collectionId);
    if (collectionIndex >= 0) {
        ui->comboCollection->setCurrentIndex(collectionIndex);
    }

    ui->recurrenceEditor->setRule(data.recurrenceRule);
    ui->recurrenceEditor->setEnabled(m_allowRecurrenceEdit);
    updateAllDayState();
}

void DialogAppointment::updateAllDayState()
{
    const bool timed = !ui->checkBoxAllDay->isChecked();
    ui->timeEditStart->setEnabled(timed);
    ui->timeEditEnd->setEnabled(timed);
    ui->labelStartTime->setEnabled(timed);
    ui->labelEndTime->setEnabled(timed);
}

void DialogAppointment::browseAttachment()
{
    const QString fileName = QFileDialog::getOpenFileName(this, tr("Select Attachment"));
    if (!fileName.isEmpty()) {
        ui->lineEditAttachment->setText(QUrl::fromLocalFile(fileName).toString());
    }
}
