#include "dialogtask.h"
#include "ui_dialogtask.h"

#include <QCheckBox>
#include <QDateEdit>
#include <QGroupBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QTextEdit>
#include <QTimeEdit>

DialogTask::DialogTask(QWidget *parent, const State &state)
    : QDialog(parent)
    , ui(std::make_unique<Ui::DialogTask>())
{
    setupUi(state);
    setData(state.data);
    ui->lineEditTitle->setFocus();
}

void DialogTask::setupUi(const State &state)
{
    ui->setupUi(this);
    setWindowTitle(state.windowTitle);

    for (const QPair<QString, QString> &option : state.collectionOptions)
    {
        ui->comboCollection->addItem(option.first, option.second);
    }
    if (state.currentCollectionIndex >= 0 && state.currentCollectionIndex < ui->comboCollection->count())
    {
        ui->comboCollection->setCurrentIndex(state.currentCollectionIndex);
    }
    ui->comboCollection->setEnabled(ui->comboCollection->count() > 1);

    ui->dateEditDue->setLocale(state.locale);
    connect(ui->checkBoxDue, &QCheckBox::toggled, this, &DialogTask::setDueControlsEnabled);
    connect(ui->dateEditDue, &QDateEdit::dateChanged, ui->recurrenceEditor, &RecurrenceEditor::setAnchorDate);
    connect(ui->recurrenceEditor, &QGroupBox::toggled, this, [this](bool checked) {
        if (checked)
        {
            ui->checkBoxDue->setChecked(true);
        }
    });
}

DialogTask::~DialogTask() = default;

TaskFields DialogTask::data() const
{
    TaskFields value;
    value.title = ui->lineEditTitle->text().trimmed();
    value.description = ui->textEditNotes->toPlainText().trimmed();
    value.collectionId = ui->comboCollection->currentData().toString();
    value.hasDue = ui->checkBoxDue->isChecked() || ui->recurrenceEditor->rule().repeats;
    value.due = value.hasDue ? QDateTime(ui->dateEditDue->date(), ui->timeEditDue->time()) : QDateTime();
    value.priority = ui->comboPriority->priority();
    value.completed = ui->checkBoxCompleted->isChecked();
    value.rollForward = ui->checkBoxRollForward->isChecked();
    value.earlyWarningDays = ui->spinBoxEarlyWarning->value();
    value.highlightMode = ui->comboHighlight->mode();
    value.recurrenceRule = ui->recurrenceEditor->rule();
    return value;
}

void DialogTask::accept()
{
    const QString error = data().validationError();
    if (!error.isEmpty())
    {
        QMessageBox::information(this, tr("Empty Details"), error);
        return;
    }
    QDialog::accept();
}

void DialogTask::setData(const TaskFields &data)
{
    ui->lineEditTitle->setText(data.title);
    ui->textEditNotes->setPlainText(data.description);
    ui->comboHighlight->setMode(data.highlightMode);
    ui->spinBoxEarlyWarning->setValue(data.earlyWarningDays);

    const int collectionIndex = ui->comboCollection->findData(data.collectionId);
    if (collectionIndex >= 0)
    {
        ui->comboCollection->setCurrentIndex(collectionIndex);
    }

    ui->dateEditDue->setDate(data.due.date().isValid() ? data.due.date() : QDate::currentDate());
    ui->recurrenceEditor->setAnchorDate(ui->dateEditDue->date());
    ui->timeEditDue->setTime(data.due.time().isValid() ? data.due.time() : QTime(9, 0));
    ui->checkBoxDue->setChecked(data.hasDue);
    setDueControlsEnabled(data.hasDue);

    ui->comboPriority->setPriority(data.priority);
    ui->checkBoxCompleted->setChecked(data.completed);
    ui->checkBoxRollForward->setChecked(data.rollForward);
    ui->recurrenceEditor->setRule(data.recurrenceRule);
}

void DialogTask::setDueControlsEnabled(bool enabled)
{
    ui->labelDueDate->setEnabled(enabled);
    ui->labelDueTime->setEnabled(enabled);
    ui->dateEditDue->setEnabled(enabled);
    ui->timeEditDue->setEnabled(enabled);
}
