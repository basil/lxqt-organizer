#include "printdialog.h"
#include "ui_printdialog.h"
#include "ui_reportprintdialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QIcon>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>

namespace {

enum RangeId
{
    OneDay = 1,
    TwoDays = 2,
    SixDays = 6,
    NineDays = 9,
    TwelveDays = 12,
    Month = -1,
    Other = -2
};

} // namespace

PrintDialog::PrintDialog(const QDate &startDate, OutputMode defaultOutputMode, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::PrintDialog)
    , outputMode_(defaultOutputMode)
    , startDate_(startDate.isValid() ? startDate : QDate::currentDate())
{
    ui->setupUi(this);

    switch (outputMode_)
    {
    case OutputMode::SavePdf:
        setWindowTitle(tr("Export PDF"));
        break;
    case OutputMode::Preview:
        setWindowTitle(tr("Print Preview Options"));
        break;
    case OutputMode::Print:
        setWindowTitle(tr("Print Options"));
        break;
    }

    ui->rangeCombo->addItem(tr("One day"), OneDay);
    ui->rangeCombo->addItem(tr("Two days"), TwoDays);
    ui->rangeCombo->addItem(tr("Six days"), SixDays);
    ui->rangeCombo->addItem(tr("Nine days"), NineDays);
    ui->rangeCombo->addItem(tr("Twelve days"), TwelveDays);
    ui->rangeCombo->addItem(tr("Current month"), Month);
    ui->rangeCombo->addItem(tr("Custom number of days"), Other);
    ui->rangeCombo->setCurrentIndex(ui->rangeCombo->findData(Month));

    ui->paperCombo->addItem(tr("US Letter"), QPageSize::Letter);
    ui->paperCombo->addItem(tr("A4"), QPageSize::A4);

    const bool savePdf = outputMode_ == OutputMode::SavePdf;
    ui->labelFile->setVisible(savePdf);
    ui->fileRowWidget->setVisible(savePdf);
    if (outputMode_ == OutputMode::SavePdf)
    {
        ui->fileNameEdit->setText(QStringLiteral("cal.pdf"));
    }

    ui->browseButton->setIcon(QIcon::fromTheme(QStringLiteral("document-open")));
    if (QPushButton *okButton = ui->buttonBox->button(QDialogButtonBox::Ok))
    {
        switch (outputMode_)
        {
        case OutputMode::SavePdf:
            okButton->setText(tr("Export"));
            okButton->setIcon(QIcon::fromTheme(QStringLiteral("document-save-as")));
            break;
        case OutputMode::Preview:
            okButton->setText(tr("Preview"));
            okButton->setIcon(QIcon::fromTheme(QStringLiteral("document-print-preview")));
            break;
        case OutputMode::Print:
            okButton->setText(tr("Print"));
            okButton->setIcon(QIcon::fromTheme(QStringLiteral("document-print")));
            break;
        }
    }

    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(ui->browseButton, &QPushButton::clicked, this, &PrintDialog::browseFile);
    connect(ui->rangeCombo, &QComboBox::currentIndexChanged, this, &PrintDialog::updateControls);
    connect(ui->otherDaysSpin, &QSpinBox::valueChanged, this, [this] {
        ui->rangeCombo->setCurrentIndex(ui->rangeCombo->findData(Other));
    });

    updateControls();
}

PrintDialog::~PrintDialog()
{
    delete ui;
}

PrintOptions PrintDialog::printOptions() const
{
    PrintOptions options;
    options.startDate = startDate_;

    const int rangeId = ui->rangeCombo->currentData().toInt();
    if (rangeId == Month)
    {
        options.range = PrintOptions::Range::Month;
        options.dayCount = 1;
    }
    else
    {
        options.range = PrintOptions::Range::Days;
        options.dayCount = rangeId == Other ? ui->otherDaysSpin->value() : qMax(1, rangeId);
    }

    options.paperSize = static_cast<QPageSize::PageSizeId>(ui->paperCombo->currentData().toInt());
    return options;
}

PrintDialog::OutputMode PrintDialog::outputMode() const
{
    return outputMode_;
}

QString PrintDialog::fileName() const
{
    return outputMode_ == OutputMode::SavePdf ? ui->fileNameEdit->text().trimmed() : QString();
}

void PrintDialog::browseFile()
{
    const QString selectedFileName =
        QFileDialog::getSaveFileName(this, tr("Save PDF"), fileName(), tr("PDF Files (*.pdf);;All Files (*)"));
    if (!selectedFileName.isEmpty())
    {
        ui->fileNameEdit->setText(selectedFileName);
    }
}

void PrintDialog::updateControls()
{
    ui->otherDaysSpin->setEnabled(ui->rangeCombo->currentData().toInt() == Other);
}

ReportPrintDialog::ReportPrintDialog(OutputMode defaultOutputMode, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::ReportPrintDialog)
    , outputMode_(defaultOutputMode)
{
    ui->setupUi(this);

    switch (outputMode_)
    {
    case OutputMode::SavePdf:
        setWindowTitle(tr("Export PDF"));
        break;
    case OutputMode::Preview:
        setWindowTitle(tr("Print Preview Options"));
        break;
    case OutputMode::Print:
        setWindowTitle(tr("Print Options"));
        break;
    }

    ui->paperCombo->addItem(tr("US Letter"), QPageSize::Letter);
    ui->paperCombo->addItem(tr("A4"), QPageSize::A4);

    const bool savePdf = outputMode_ == OutputMode::SavePdf;
    ui->labelFile->setVisible(savePdf);
    ui->fileRowWidget->setVisible(savePdf);
    if (outputMode_ == OutputMode::SavePdf)
    {
        ui->fileNameEdit->setText(QStringLiteral("report.pdf"));
    }

    ui->browseButton->setIcon(QIcon::fromTheme(QStringLiteral("document-open")));
    if (QPushButton *okButton = ui->buttonBox->button(QDialogButtonBox::Ok))
    {
        switch (outputMode_)
        {
        case OutputMode::SavePdf:
            okButton->setText(tr("Export"));
            okButton->setIcon(QIcon::fromTheme(QStringLiteral("document-save-as")));
            break;
        case OutputMode::Preview:
            okButton->setText(tr("Preview"));
            okButton->setIcon(QIcon::fromTheme(QStringLiteral("document-print-preview")));
            break;
        case OutputMode::Print:
            okButton->setText(tr("Print"));
            okButton->setIcon(QIcon::fromTheme(QStringLiteral("document-print")));
            break;
        }
    }

    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(ui->browseButton, &QPushButton::clicked, this, &ReportPrintDialog::browseFile);

    updateControls();
}

ReportPrintDialog::~ReportPrintDialog()
{
    delete ui;
}

ReportPrintDialog::OutputMode ReportPrintDialog::outputMode() const
{
    return outputMode_;
}

QPageSize::PageSizeId ReportPrintDialog::paperSize() const
{
    return static_cast<QPageSize::PageSizeId>(ui->paperCombo->currentData().toInt());
}

QString ReportPrintDialog::fileName() const
{
    return outputMode_ == OutputMode::SavePdf ? ui->fileNameEdit->text().trimmed() : QString();
}

void ReportPrintDialog::browseFile()
{
    const QString selectedFileName =
        QFileDialog::getSaveFileName(this, tr("Save PDF"), fileName(), tr("PDF Files (*.pdf);;All Files (*)"));
    if (!selectedFileName.isEmpty())
    {
        ui->fileNameEdit->setText(selectedFileName);
    }
}

void ReportPrintDialog::updateControls()
{}
