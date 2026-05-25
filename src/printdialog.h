#ifndef PRINTDIALOG_H
#define PRINTDIALOG_H

#include "printrenderer.h"

#include <QDialog>

class QButtonGroup;
class QComboBox;
class QLineEdit;
class QSpinBox;

namespace Ui {
class PrintDialog;
class ReportPrintDialog;
} // namespace Ui

class PrintDialog : public QDialog
{
    Q_OBJECT

public:
    enum class OutputMode
    {
        SavePdf,
        Preview,
        Print
    };

    explicit PrintDialog(const QDate &startDate, OutputMode defaultOutputMode, QWidget *parent = nullptr);
    ~PrintDialog();

    PrintOptions printOptions() const;
    OutputMode outputMode() const;
    QString fileName() const;

private:
    void browseFile();
    void updateControls();

    Ui::PrintDialog *ui = nullptr;
    OutputMode outputMode_ = OutputMode::Print;
    QDate startDate_;
};

class ReportPrintDialog : public QDialog
{
    Q_OBJECT

public:
    using OutputMode = PrintDialog::OutputMode;

    explicit ReportPrintDialog(OutputMode defaultOutputMode, QWidget *parent = nullptr);
    ~ReportPrintDialog();

    OutputMode outputMode() const;
    QPageSize::PageSizeId paperSize() const;
    QString fileName() const;

private:
    void browseFile();
    void updateControls();

    Ui::ReportPrintDialog *ui = nullptr;
    OutputMode outputMode_ = OutputMode::Print;
};

#endif // PRINTDIALOG_H
