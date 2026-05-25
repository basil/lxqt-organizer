#ifndef PRINTOUTPUT_H
#define PRINTOUTPUT_H

#include "printdialog.h"
#include "printrenderer.h"

#include <QPageSize>
#include <QString>

#include <functional>

class QPagedPaintDevice;
class QWidget;

namespace PrintOutput {

using PdfRenderCallback = std::function<bool(const QString &)>;
using PrinterRenderCallback = std::function<bool(QPagedPaintDevice *)>;

struct Options
{
    PrintDialog::OutputMode outputMode = PrintDialog::OutputMode::Print;
    QPageSize::PageSizeId paperSize = QPageSize::Letter;
    QString defaultFileName;
    QString selectedFileName;
    QString printDialogTitle;
};

void run(QWidget *parent,
         const Options &options,
         const PdfRenderCallback &renderPdf,
         const PrinterRenderCallback &renderPreview,
         const PrinterRenderCallback &renderPrint);

void runListing(QWidget *parent,
                PrintListingRequest request,
                PrintDialog::OutputMode defaultOutputMode,
                const QString &printDialogTitle);

} // namespace PrintOutput

#endif // PRINTOUTPUT_H
