#include "printoutput.h"

#include "printrenderer.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QObject>
#include <QPageLayout>
#include <QPrintDialog>
#include <QPrintPreviewDialog>
#include <QPrinter>

namespace {

void configurePrinter(QPrinter *printer, QPageSize::PageSizeId paperSize)
{
    printer->setFullPage(true);
    printer->setPageSize(QPageSize(paperSize));
    printer->setPageOrientation(QPageLayout::Landscape);
}

QString resolvedPdfFileName(QWidget *parent, QString fileName, const QString &defaultFileName)
{
    if (fileName.isEmpty())
    {
        fileName = QFileDialog::getSaveFileName(
            parent, QObject::tr("Save PDF"), defaultFileName, QObject::tr("PDF Files (*.pdf);;All Files (*)"));
        if (fileName.isEmpty())
        {
            return {};
        }
    }

    if (QFileInfo(fileName).suffix().isEmpty())
    {
        fileName.append(QStringLiteral(".pdf"));
    }
    return fileName;
}

QString printDialogTitle(const PrintOutput::Options &options)
{
    return options.printDialogTitle.isEmpty() ? QObject::tr("Print") : options.printDialogTitle;
}

} // namespace

namespace PrintOutput {

void run(QWidget *parent,
         const Options &options,
         const PdfRenderCallback &renderPdf,
         const PrinterRenderCallback &renderPreview,
         const PrinterRenderCallback &renderPrint)
{
    switch (options.outputMode)
    {
    case PrintDialog::OutputMode::SavePdf: {
        const QString fileName = resolvedPdfFileName(parent, options.selectedFileName, options.defaultFileName);
        if (fileName.isEmpty())
        {
            return;
        }
        if (!renderPdf(fileName))
        {
            QMessageBox::warning(parent, QObject::tr("Organizer"), QObject::tr("Could not save PDF."));
        }
        break;
    }
    case PrintDialog::OutputMode::Preview: {
        QPrinter printer(QPrinter::HighResolution);
        configurePrinter(&printer, options.paperSize);

        QPrintPreviewDialog preview(&printer, parent);
        preview.setWindowTitle(QObject::tr("Print Preview"));
        QObject::connect(&preview,
                         &QPrintPreviewDialog::paintRequested,
                         &preview,
                         [renderPreview](QPrinter *previewPrinter) { renderPreview(previewPrinter); });
        preview.exec();
        break;
    }
    case PrintDialog::OutputMode::Print: {
        QPrinter printer(QPrinter::HighResolution);
        configurePrinter(&printer, options.paperSize);

        QPrintDialog printDialog(&printer, parent);
        printDialog.setWindowTitle(printDialogTitle(options));
        if (printDialog.exec() != QDialog::Accepted)
        {
            return;
        }
        if (!renderPrint(&printer))
        {
            QMessageBox::warning(parent, QObject::tr("Organizer"), QObject::tr("Could not start printing."));
        }
        break;
    }
    }
}

void runListing(QWidget *parent,
                PrintListingRequest request,
                PrintDialog::OutputMode defaultOutputMode,
                const QString &printDialogTitle)
{
    ReportPrintDialog dialog(defaultOutputMode, parent);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    request.paperSize = dialog.paperSize();

    run(
        parent,
        {dialog.outputMode(), request.paperSize, QStringLiteral("report.pdf"), dialog.fileName(), printDialogTitle},
        [request](const QString &fileName) { return PrintRenderer::renderListingPdfFile(fileName, request); },
        [request](QPagedPaintDevice *device) { return PrintRenderer::renderListing(device, request); },
        [request](QPagedPaintDevice *device) { return PrintRenderer::renderListing(device, request); });
}

} // namespace PrintOutput
