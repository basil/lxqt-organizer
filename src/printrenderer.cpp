#include "printrenderer.h"

#include <QBuffer>
#include <QFile>
#include <QFont>
#include <QFontMetricsF>
#include <QMarginsF>
#include <QPageLayout>
#include <QPagedPaintDevice>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSizeF>
#include <QTimeZone>

#include <algorithm>
#include <cmath>

namespace {

constexpr qreal Inch = 72.0;

struct DayItem
{
    QDate date;
    int startMinutes = -1;
    bool done = false;
    bool todo = false;
    QString text;
};

struct Layout
{
    qreal pageWidth = 11.0 * Inch;
    qreal pageHeight = 8.5 * Inch;
    qreal gridWidth = 7.0;
    qreal gridHeight = 5.0;
    qreal borderWidth = 0.5 * Inch;
    qreal borderHeight = 0.3 * Inch;
    qreal headerHeight = 0.5 * Inch;
    qreal headerSep = 0.1 * Inch;
    qreal columnHeight = 0.0;
    qreal columnSep = 0.0;
    qreal titleFraction = 0.16;
    qreal fontHeight = 16.0;
    QString headerLeft;
    QString headerRight;

    qreal dayWidth() const { return (pageWidth - borderWidth * 2.0) / gridWidth; }

    qreal dayHeight() const
    {
        return (pageHeight - headerHeight - headerSep - columnHeight - columnSep - borderHeight * 2.0) / gridHeight;
    }

    qreal gridTop() const { return pageHeight - borderHeight - gridHeight * dayHeight(); }
};

QString userName()
{
    QString user = QString::fromLocal8Bit(qgetenv("USER"));
    if (user.isEmpty())
    {
        user = QString::fromLocal8Bit(qgetenv("USERNAME"));
    }
    return user;
}

QString dateText(const QDate &date, const QLocale &locale)
{
    return locale.toString(date, QStringLiteral("dddd MMMM d, yyyy"));
}

QString shortMonthName(int month)
{
    return QLocale::c().monthName(month, QLocale::ShortFormat);
}

QString shortWeekdayName(int weekday)
{
    return QLocale::c().dayName(weekday, QLocale::ShortFormat);
}

QString timeText(const QTime &time, const QLocale &locale)
{
    return locale.toString(time, QLocale::ShortFormat).remove(QChar(0x202f));
}

QString printedTimestamp(const QLocale &locale)
{
    const QDateTime now = QDateTime::currentDateTime();
    QString text = QStringLiteral("Printed %1, %2").arg(dateText(now.date(), locale), timeText(now.time(), locale));
    const QString user = userName();
    if (!user.isEmpty())
    {
        text.append(QStringLiteral(" by %1").arg(user));
    }
    return text;
}

QStringList contentLines(const QString &text)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QChar(u'\r'), QChar(u'\n'));
    QStringList lines = normalized.split(QChar(u'\n'));
    while (!lines.isEmpty() && lines.constLast().trimmed().isEmpty())
    {
        lines.removeLast();
    }
    return lines;
}

QString appointmentBody(const AppointmentOccurrence &appointment)
{
    QStringList parts;
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    const QString summary = display.summary.trimmed();
    const QString location = display.location.trimmed();
    const QString description = display.description.trimmed();
    if (!summary.isEmpty())
    {
        parts.append(summary);
    }
    if (!location.isEmpty())
    {
        parts.append(location);
    }
    if (!description.isEmpty())
    {
        parts.append(description);
    }
    return parts.join(QChar(u'\n'));
}

QString taskBody(const TaskSnapshot &task)
{
    if (task.todo.isNull())
    {
        return {};
    }

    QStringList parts;
    if (!task.todo->summary().trimmed().isEmpty())
    {
        parts.append(task.todo->summary().trimmed());
    }
    if (!task.todo->description().trimmed().isEmpty())
    {
        parts.append(task.todo->description().trimmed());
    }
    return parts.join(QChar(u'\n'));
}

QString itemText(const AppointmentOccurrence &appointment, const QDate &date, const QLocale &locale)
{
    QString text;
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
    if (!display.allDay)
    {
        const QTime start = appointment.start.time();
        const QTime finish = appointment.end.time();
        text = QStringLiteral("%1 to %2\n").arg(timeText(start, locale), timeText(finish, locale));
    }

    text.append(appointmentBody(appointment));
    Q_UNUSED(date)
    return text.trimmed();
}

bool taskOccursOn(const TaskSnapshot &task, const QDate &date)
{
    if (task.todo.isNull() || !task.todo->hasDueDate() || !date.isValid())
    {
        return false;
    }
    if (task.todo->recurs())
    {
        return task.todo->recursOn(date, QTimeZone::systemTimeZone());
    }
    return task.todo->dtDue().date() == date;
}

QList<DayItem> dayItems(const PrintRequest &request, const QDate &date)
{
    QList<DayItem> items;

    for (const TaskSnapshot &task : request.tasks)
    {
        if (!taskOccursOn(task, date))
        {
            continue;
        }
        DayItem item;
        item.date = date;
        item.done = !task.todo.isNull() && task.todo->isCompleted();
        item.todo = true;
        item.text = taskBody(task);
        if (!item.text.isEmpty())
        {
            items.append(item);
        }
    }

    for (const AppointmentOccurrence &appointment : request.appointments)
    {
        if (!appointment.start.isValid() || !appointment.end.isValid() || appointment.start.date() > date ||
            appointment.end.date() < date)
        {
            continue;
        }
        DayItem item;
        item.date = date;
        const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(appointment);
        item.done = display.completed;
        item.todo = false;
        item.startMinutes =
            display.allDay ? -1 : appointment.start.time().hour() * 60 + appointment.start.time().minute();
        item.text = itemText(appointment, date, request.locale);
        if (!item.text.isEmpty())
        {
            items.append(item);
        }
    }

    std::sort(items.begin(), items.end(), [](const DayItem &first, const DayItem &second) {
        if (first.startMinutes != second.startMinutes)
        {
            return first.startMinutes < second.startMinutes;
        }
        if (first.done != second.done)
        {
            return first.done;
        }
        if (first.todo != second.todo)
        {
            return first.todo;
        }
        return first.text.localeAwareCompare(second.text) < 0;
    });

    return items;
}

QStringList wrappedParagraph(const QString &paragraph, const QFontMetricsF &metrics, qreal width)
{
    const QString trimmed = paragraph.trimmed();
    if (trimmed.isEmpty())
    {
        return QStringList(QString());
    }

    QStringList lines;
    QString current;
    const QStringList words = trimmed.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    for (const QString &word : words)
    {
        const QString candidate = current.isEmpty() ? word : current + QLatin1Char(' ') + word;
        if (!current.isEmpty() && metrics.horizontalAdvance(candidate) > width)
        {
            lines.append(current);
            current = word;
        }
        else
        {
            current = candidate;
        }
    }
    if (!current.isEmpty())
    {
        lines.append(current);
    }
    return lines;
}

QStringList wrappedLines(const QString &text, const QFontMetricsF &metrics, qreal width)
{
    QStringList result;
    for (const QString &line : contentLines(text))
    {
        result.append(wrappedParagraph(line, metrics, width));
    }
    return result;
}

QFont printFont(qreal size, bool bold = false)
{
    QFont font(QStringLiteral("Times New Roman"));
    font.setPixelSize(qMax(1, qRound(size)));
    font.setBold(bold);
    return font;
}

qreal printFontSize(const QFont &font)
{
    return font.pixelSize() > 0 ? font.pixelSize() : font.pointSizeF();
}

int lineCountForItems(const QList<DayItem> &items, const QFont &font, qreal width)
{
    QFontMetricsF metrics(font);
    int lines = 0;
    for (const DayItem &item : items)
    {
        lines += wrappedLines(item.text, metrics, width).size();
    }
    return lines;
}

QFont fittedItemFont(const QList<DayItem> &items, const Layout &layout, qreal availableHeight, qreal lineWidth)
{
    qreal size = layout.fontHeight;
    while (size > 3.0)
    {
        QFont font = printFont(size);
        const qreal lineHeight = size * 1.1;
        if (lineCountForItems(items, font, lineWidth) * lineHeight <= availableHeight)
        {
            return font;
        }
        size -= 1.0;
    }

    return printFont(3.0);
}

void drawHeader(QPainter *painter, const Layout &layout, qreal headerHeight, const QString &left, const QString &right)
{
    QFont font = printFont(headerHeight * 0.8);
    painter->setFont(font);
    painter->setPen(Qt::black);

    const QFontMetricsF metrics(font);
    const qreal baseline = layout.borderHeight + headerHeight;
    if (!left.isEmpty())
    {
        painter->drawText(QPointF(layout.borderWidth, baseline), left);
    }
    if (!right.isEmpty())
    {
        painter->drawText(QPointF(layout.pageWidth - layout.borderWidth - metrics.horizontalAdvance(right), baseline),
                          right);
    }
}

void drawColumnHead(QPainter *painter, const Layout &layout, int column, const QString &center)
{
    QFont font = printFont(layout.columnHeight * 0.8);
    painter->setFont(font);
    painter->setPen(Qt::black);

    const QFontMetricsF metrics(font);
    const qreal x = layout.borderWidth + layout.dayWidth() * column;
    const qreal baseline = layout.gridTop() - layout.columnSep;
    painter->drawText(QPointF(x + (layout.dayWidth() - metrics.horizontalAdvance(center)) / 2.0, baseline), center);
}

void drawDay(QPainter *painter,
             const Layout &layout,
             int row,
             int column,
             const QString &leftTitle,
             const QString &rightTitle,
             const QList<DayItem> &items)
{
    const qreal dayWidth = layout.dayWidth();
    const qreal dayHeight = layout.dayHeight();
    const qreal titleHeight = dayHeight * layout.titleFraction;
    const qreal x = layout.borderWidth + dayWidth * column;
    const qreal y = layout.gridTop() + dayHeight * row;
    const QRectF dayRect(x, y, dayWidth, dayHeight);

    QFont titleFont = printFont(titleHeight * 0.8);
    QFontMetricsF titleMetrics(titleFont);
    QRectF titleRect = leftTitle.isEmpty() ? QRectF(dayRect.right() - titleMetrics.horizontalAdvance(rightTitle) * 1.4,
                                                    y,
                                                    titleMetrics.horizontalAdvance(rightTitle) * 1.4,
                                                    titleHeight)
                                           : QRectF(x, y, dayWidth, titleHeight);

    painter->setPen(QPen(Qt::black, 1.0));
    painter->setBrush(QColor(230, 230, 230));
    painter->drawRect(titleRect);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(Qt::black, 3.0));
    painter->drawRect(dayRect);

    painter->setPen(Qt::black);
    painter->setFont(titleFont);
    const qreal titleBaseline = y + titleHeight * 0.8;
    if (!leftTitle.isEmpty())
    {
        painter->drawText(QPointF(x + titleHeight * 0.2, titleBaseline), leftTitle);
    }
    if (!rightTitle.isEmpty())
    {
        painter->drawText(
            QPointF(dayRect.right() - titleHeight * 0.2 - titleMetrics.horizontalAdvance(rightTitle), titleBaseline),
            rightTitle);
    }

    painter->save();
    painter->setClipRect(dayRect.adjusted(0, titleHeight, 0, 0));

    const qreal dayBorder = 4.0;
    const qreal lineWidth = dayWidth - dayBorder * 4.0;
    qreal textTop = y + titleHeight + dayBorder;
    qreal availableHeight = dayHeight - titleHeight - dayBorder * 2.0;
    if (leftTitle.isEmpty())
    {
        QFont testFont = printFont(layout.fontHeight);
        if (lineCountForItems(items, testFont, lineWidth) * layout.fontHeight * 1.1 > availableHeight)
        {
            textTop = y + dayBorder;
            availableHeight += titleHeight;
        }
    }

    const QFont itemFont = fittedItemFont(items, layout, availableHeight, lineWidth);
    QFontMetricsF itemMetrics(itemFont);
    const qreal lineHeight = printFontSize(itemFont) * 1.1;
    qreal baseline = textTop + lineHeight * 0.9;
    painter->setFont(itemFont);
    painter->setPen(Qt::black);

    for (const DayItem &item : items)
    {
        const QStringList lines = wrappedLines(item.text, itemMetrics, lineWidth);
        for (const QString &line : lines)
        {
            painter->drawText(QPointF(x + dayBorder * 2.0, baseline), line);
            baseline += lineHeight;
        }
        painter->setPen(QPen(Qt::black, 0.0));
        painter->drawLine(QPointF(x, baseline - lineHeight * 0.2),
                          QPointF(dayRect.right(), baseline - lineHeight * 0.2));
        painter->setPen(Qt::black);
    }

    painter->restore();
}

void renderMonth(QPainter *painter, const PrintRequest &request, const QDate &pageDate, const QSizeF &pageSize)
{
    const QDate start(pageDate.year(), pageDate.month(), 1);
    const QDate finish(pageDate.year(), pageDate.month(), start.daysInMonth());
    const int firstColumn = request.mondayFirst ? start.dayOfWeek() - 1 : start.dayOfWeek() % 7;
    const int rowCount = (firstColumn + start.daysInMonth() + 6) / 7;

    Layout layout;
    layout.pageWidth = pageSize.width();
    layout.pageHeight = pageSize.height();
    layout.gridWidth = 7.0;
    layout.gridHeight = rowCount;
    layout.borderWidth = 0.5 * Inch;
    layout.borderHeight = 0.3 * Inch;
    layout.headerHeight = 0.5 * Inch;
    layout.headerSep = 0.1 * Inch;
    layout.columnHeight = 0.3 * Inch;
    layout.columnSep = 0.1 * Inch;
    layout.titleFraction = 0.25;
    layout.fontHeight = 10.0;
    layout.headerLeft =
        QStringLiteral("%1, %2").arg(QLocale::c().monthName(pageDate.month()), QString::number(pageDate.year()));

    drawHeader(painter, layout, layout.headerHeight / 2.0, {}, printedTimestamp(request.locale));
    drawHeader(painter, layout, layout.headerHeight, layout.headerLeft, {});

    const QList<int> weekdays = request.mondayFirst ? QList<int>{1, 2, 3, 4, 5, 6, 7} : QList<int>{7, 1, 2, 3, 4, 5, 6};
    for (int column = 0; column < weekdays.size(); ++column)
    {
        drawColumnHead(painter, layout, column, shortWeekdayName(weekdays.at(column)));
    }

    int column = firstColumn;
    int row = 0;

    for (QDate date = start; date <= finish; date = date.addDays(1))
    {
        drawDay(painter, layout, row, column, {}, QString::number(date.day()), dayItems(request, date));
        ++column;
        if (column == 7)
        {
            column = 0;
            ++row;
        }
    }
}

void renderDays(
    QPainter *painter, const PrintRequest &request, const QDate &startDate, int count, const QSizeF &pageSize)
{
    Layout layout;
    layout.pageWidth = pageSize.width();
    layout.pageHeight = pageSize.height();
    const int columns = qMax(1, static_cast<int>(std::round(std::sqrt(count * 11.0 / 8.5))));
    const int rows = (count + columns - 1) / columns;
    layout.gridWidth = columns;
    layout.gridHeight = rows;
    layout.borderWidth = 0.5 * Inch;
    layout.borderHeight = 0.3 * Inch;
    layout.headerHeight = 0.5 * Inch;
    layout.headerSep = 0.1 * Inch;
    layout.columnHeight = 0.0;
    layout.columnSep = 0.0;
    layout.titleFraction = 0.1;
    layout.fontHeight = 16.0;

    const QDate finishDate = startDate.addDays(count - 1);
    layout.headerLeft = startDate.year() == finishDate.year()
                            ? QString::number(startDate.year())
                            : QStringLiteral("%1 - %2").arg(startDate.year()).arg(finishDate.year());

    drawHeader(painter, layout, layout.headerHeight / 2.0, {}, printedTimestamp(request.locale));
    drawHeader(painter, layout, layout.headerHeight, layout.headerLeft, {});

    int column = 0;
    int row = 0;
    for (int i = 0; i < count; ++i)
    {
        const QDate date = startDate.addDays(i);
        const QString left = shortWeekdayName(date.dayOfWeek());
        const QString right = QStringLiteral("%1 %2").arg(shortMonthName(date.month()), QString::number(date.day()));
        drawDay(painter, layout, row, column, left, right, dayItems(request, date));

        ++column;
        if (column == columns)
        {
            column = 0;
            ++row;
        }
    }
}

QPageLayout landscapePageLayout(QPageSize::PageSizeId paperSize)
{
    return QPageLayout(QPageSize(paperSize), QPageLayout::Landscape, QMarginsF(0, 0, 0, 0), QPageLayout::Point);
}

void configurePage(QPagedPaintDevice *device, QPageSize::PageSizeId paperSize)
{
    if (!device)
    {
        return;
    }

    const QPageLayout currentLayout = device->pageLayout();
    const QPageSize pageSize = currentLayout.pageSize().isValid() ? currentLayout.pageSize() : QPageSize(paperSize);
    const QPageLayout::Orientation orientation =
        currentLayout.orientation() == QPageLayout::Portrait ? QPageLayout::Portrait : QPageLayout::Landscape;
    device->setPageLayout(QPageLayout(pageSize, orientation, QMarginsF(0, 0, 0, 0), QPageLayout::Point));
}

QString elidedText(const QString &text, const QFontMetricsF &metrics, qreal width)
{
    return metrics.elidedText(text.simplified(), Qt::ElideRight, width);
}

QList<qreal> listingColumnWidths(const QStringList &headers, const QList<QStringList> &rows, qreal tableWidth)
{
    const int columns = qMax(1, headers.size());
    QList<qreal> weights;
    weights.reserve(columns);
    for (int column = 0; column < columns; ++column)
    {
        qsizetype maxLength = headers.value(column).size();
        for (const QStringList &row : rows)
        {
            maxLength = qMax(maxLength, row.value(column).size());
        }
        weights.append(qBound<qreal>(8.0, static_cast<qreal>(maxLength), 36.0));
    }

    qreal totalWeight = 0.0;
    for (qreal weight : weights)
    {
        totalWeight += weight;
    }

    QList<qreal> widths;
    widths.reserve(columns);
    for (qreal weight : weights)
    {
        widths.append(tableWidth * weight / qMax<qreal>(1.0, totalWeight));
    }
    return widths;
}

void drawListingPageHeader(QPainter *painter, const Layout &layout, const QString &title, const QLocale &locale)
{
    drawHeader(painter, layout, layout.headerHeight / 2.0, {}, printedTimestamp(locale));
    drawHeader(painter, layout, layout.headerHeight, title, {});
}

bool renderListingPage(QPainter *painter,
                       QPagedPaintDevice *device,
                       const PrintListingRequest &request,
                       const QRectF &logicalPage)
{
    Layout layout;
    layout.pageWidth = logicalPage.width();
    layout.pageHeight = logicalPage.height();
    layout.borderWidth = 0.5 * Inch;
    layout.borderHeight = 0.3 * Inch;
    layout.headerHeight = 0.5 * Inch;
    layout.headerSep = 0.1 * Inch;

    const qreal tableLeft = layout.borderWidth;
    const qreal tableTop = layout.borderHeight + layout.headerHeight + layout.headerSep;
    const qreal tableWidth = layout.pageWidth - layout.borderWidth * 2.0;
    const qreal tableBottom = layout.pageHeight - layout.borderHeight;
    const QList<qreal> widths = listingColumnWidths(request.headers, request.rows, tableWidth);

    QFont headerFont = printFont(10.0, true);
    QFont bodyFont = printFont(9.0);
    QFontMetricsF headerMetrics(headerFont);
    QFontMetricsF bodyMetrics(bodyFont);
    const qreal rowHeight = qMax(headerMetrics.height(), bodyMetrics.height()) + 8.0;
    const qreal cellPad = 4.0;

    auto drawHeaderRow = [&](qreal y) {
        painter->setFont(headerFont);
        painter->setPen(QPen(Qt::black, 1.0));
        painter->setBrush(QColor(230, 230, 230));
        qreal x = tableLeft;
        for (int column = 0; column < widths.size(); ++column)
        {
            const QRectF rect(x, y, widths.at(column), rowHeight);
            painter->drawRect(rect);
            painter->drawText(QPointF(rect.left() + cellPad, rect.top() + cellPad + headerMetrics.ascent()),
                              elidedText(request.headers.value(column), headerMetrics, rect.width() - cellPad * 2.0));
            x += rect.width();
        }
        painter->setBrush(Qt::NoBrush);
    };

    drawListingPageHeader(painter, layout, request.title, request.locale);
    qreal y = tableTop;
    drawHeaderRow(y);
    y += rowHeight;

    painter->setFont(bodyFont);
    int rowIndex = 0;
    for (const QStringList &row : request.rows)
    {
        if (y + rowHeight > tableBottom)
        {
            if (!device->newPage())
            {
                return false;
            }
            painter->fillRect(logicalPage, Qt::white);
            drawListingPageHeader(painter, layout, request.title, request.locale);
            y = tableTop;
            drawHeaderRow(y);
            y += rowHeight;
            painter->setFont(bodyFont);
        }

        painter->setPen(QPen(Qt::black, 0.5));
        painter->setBrush(rowIndex % 2 == 0 ? Qt::white : QColor(246, 246, 246));
        qreal x = tableLeft;
        for (int column = 0; column < widths.size(); ++column)
        {
            const QRectF rect(x, y, widths.at(column), rowHeight);
            painter->drawRect(rect);
            painter->drawText(QPointF(rect.left() + cellPad, rect.top() + cellPad + bodyMetrics.ascent()),
                              elidedText(row.value(column), bodyMetrics, rect.width() - cellPad * 2.0));
            x += rect.width();
        }
        painter->setBrush(Qt::NoBrush);
        y += rowHeight;
        ++rowIndex;
    }

    return true;
}

} // namespace

QPair<QDate, QDate> PrintRenderer::dateRange(const PrintOptions &options)
{
    const QDate start = options.startDate.isValid() ? options.startDate : QDate::currentDate();
    if (options.range == PrintOptions::Range::Month)
    {
        const QDate first(start.year(), start.month(), 1);
        return {first, first.addDays(first.daysInMonth() - 1)};
    }
    const int count = qMax(1, options.dayCount);
    return {start, start.addDays(count - 1)};
}

bool PrintRenderer::render(QPagedPaintDevice *device, const PrintRequest &request)
{
    if (!device)
    {
        return false;
    }

    configurePage(device, request.options.paperSize);

    QPainter painter;
    if (!painter.begin(device))
    {
        return false;
    }

    const QPageLayout pageLayout = device->pageLayout();
    QRectF logicalPage = pageLayout.fullRect(QPageLayout::Point);
    if (!logicalPage.isValid() || logicalPage.width() <= 0 || logicalPage.height() <= 0)
    {
        logicalPage = QRectF(0, 0, 11.0 * Inch, 8.5 * Inch);
    }

    const QRect viewport = painter.viewport();
    painter.scale(viewport.width() / logicalPage.width(), viewport.height() / logicalPage.height());
    painter.translate(-logicalPage.left(), -logicalPage.top());
    painter.fillRect(logicalPage, Qt::white);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QDate startDate = request.options.startDate.isValid() ? request.options.startDate : QDate::currentDate();
    if (request.options.range == PrintOptions::Range::Month)
    {
        renderMonth(&painter, request, startDate, logicalPage.size());
    }
    else
    {
        renderDays(&painter, request, startDate, qMax(1, request.options.dayCount), logicalPage.size());
    }

    painter.end();
    return true;
}

QByteArray PrintRenderer::renderPdfData(const PrintRequest &request)
{
    QByteArray output;
    QBuffer buffer(&output);
    if (!buffer.open(QIODevice::WriteOnly))
    {
        return {};
    }

    QPdfWriter writer(&buffer);
    writer.setResolution(72);
    writer.setPageLayout(landscapePageLayout(request.options.paperSize));
    if (!render(&writer, request))
    {
        return {};
    }
    return output;
}

bool PrintRenderer::renderPdfFile(const QString &fileName, const PrintRequest &request)
{
    if (fileName.isEmpty())
    {
        return false;
    }

    QPdfWriter writer(fileName);
    writer.setResolution(72);
    writer.setPageLayout(landscapePageLayout(request.options.paperSize));
    return render(&writer, request);
}

bool PrintRenderer::renderListing(QPagedPaintDevice *device, const PrintListingRequest &request)
{
    if (!device)
    {
        return false;
    }

    configurePage(device, request.paperSize);

    QPainter painter;
    if (!painter.begin(device))
    {
        return false;
    }

    const QPageLayout pageLayout = device->pageLayout();
    QRectF logicalPage = pageLayout.fullRect(QPageLayout::Point);
    if (!logicalPage.isValid() || logicalPage.width() <= 0 || logicalPage.height() <= 0)
    {
        logicalPage = QRectF(0, 0, 11.0 * Inch, 8.5 * Inch);
    }

    const QRect viewport = painter.viewport();
    painter.scale(viewport.width() / logicalPage.width(), viewport.height() / logicalPage.height());
    painter.translate(-logicalPage.left(), -logicalPage.top());
    painter.fillRect(logicalPage, Qt::white);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const bool ok = renderListingPage(&painter, device, request, logicalPage);
    painter.end();
    return ok;
}

QByteArray PrintRenderer::renderListingPdfData(const PrintListingRequest &request)
{
    QByteArray output;
    QBuffer buffer(&output);
    if (!buffer.open(QIODevice::WriteOnly))
    {
        return {};
    }

    QPdfWriter writer(&buffer);
    writer.setResolution(72);
    writer.setPageLayout(landscapePageLayout(request.paperSize));
    if (!renderListing(&writer, request))
    {
        return {};
    }
    return output;
}

bool PrintRenderer::renderListingPdfFile(const QString &fileName, const PrintListingRequest &request)
{
    if (fileName.isEmpty())
    {
        return false;
    }

    QPdfWriter writer(fileName);
    writer.setResolution(72);
    writer.setPageLayout(landscapePageLayout(request.paperSize));
    return renderListing(&writer, request);
}
