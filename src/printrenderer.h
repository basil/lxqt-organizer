#ifndef PRINTRENDERER_H
#define PRINTRENDERER_H

#include "calendarsnapshot.h"

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QLocale>
#include <QPageSize>
#include <QStringList>

class QPagedPaintDevice;

struct PrintOptions
{
    enum class Range
    {
        Days,
        Month
    };

    QDate startDate;
    Range range = Range::Month;
    int dayCount = 1;
    QPageSize::PageSizeId paperSize = QPageSize::Letter;
};

struct PrintRequest
{
    PrintOptions options;
    QList<AppointmentOccurrence> appointments;
    QList<TaskSnapshot> tasks;
    QLocale locale = QLocale::system();
    bool mondayFirst = false;
};

struct PrintListingRequest
{
    QString title;
    QStringList headers;
    QList<QStringList> rows;
    QLocale locale = QLocale::system();
    QPageSize::PageSizeId paperSize = QPageSize::Letter;
};

class PrintRenderer
{
public:
    static QPair<QDate, QDate> dateRange(const PrintOptions &options);
    static bool render(QPagedPaintDevice *device, const PrintRequest &request);
    static QByteArray renderPdfData(const PrintRequest &request);
    static bool renderPdfFile(const QString &fileName, const PrintRequest &request);
    static bool renderListing(QPagedPaintDevice *device, const PrintListingRequest &request);
    static QByteArray renderListingPdfData(const PrintListingRequest &request);
    static bool renderListingPdfFile(const QString &fileName, const PrintListingRequest &request);
};

#endif // PRINTRENDERER_H
