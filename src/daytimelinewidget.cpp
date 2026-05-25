#include "daytimelinewidget.h"

#include "collectionuiutils.h"

#include <QContextMenuEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPolygon>
#include <QScrollBar>
#include <QTime>
#include <QVector>

#include <algorithm>
#include <utility>

namespace {

constexpr int labelWidth = 72;
constexpr int leftGutter = 12;
constexpr int rightPadding = 10;
constexpr int topPadding = 8;
constexpr int bottomPadding = 8;
constexpr int resizeMargin = 7;
constexpr int snapIntervalMinutes = 15;
constexpr int minimumDurationMinutes = 15;
constexpr int minutesPerDay = 24 * 60;

struct LaidOutAppointment
{
    AppointmentTimelineRow appointment;
    int startMinutes = 0;
    int endMinutes = 0;
    int column = 0;
    int columnCount = 1;
};

int roundedDownHour(int minutes)
{
    return qBound(0, minutes / 60 * 60, minutesPerDay - 60);
}

int roundedUpHour(int minutes)
{
    return qBound(60, ((minutes + 59) / 60) * 60, minutesPerDay);
}

AppointmentTimelineRow appointmentRow(const AppointmentOccurrence &appointment, const CollectionSummary &collection)
{
    return {CalendarSnapshot::appointmentDisplaySnapshot(appointment, collection),
            CalendarSnapshot::cloneAppointmentOccurrence(appointment)};
}

QList<AppointmentTimelineRow> appointmentRows(const QList<AppointmentOccurrence> &appointments,
                                              const DayTimelineWidget::CollectionSummaryProvider &provider)
{
    QList<AppointmentTimelineRow> rows;
    rows.reserve(appointments.size());
    for (const AppointmentOccurrence &appointment : appointments)
    {
        const CollectionSummary collection =
            provider ? provider(appointment.ref.storage.collectionId)
                     : CollectionSummary{appointment.ref.storage.collectionId, {}, {}, false};
        rows.append(appointmentRow(appointment, collection));
    }
    return rows;
}

QTime appointmentStartTime(const AppointmentDisplaySnapshot &appointment)
{
    return appointment.start.time();
}

QTime appointmentStartTime(const AppointmentOccurrence &appointment)
{
    return appointment.start.time();
}

QTime appointmentEndTime(const AppointmentDisplaySnapshot &appointment)
{
    return appointment.end.time();
}

QTime appointmentEndTime(const AppointmentOccurrence &appointment)
{
    return appointment.end.time();
}

bool isFullDayAppointment(const AppointmentDisplaySnapshot &appointment)
{
    return appointment.allDay;
}

QDate appointmentDisplayEndDate(const AppointmentDisplaySnapshot &appointment)
{
    if (!appointment.end.isValid())
    {
        return appointment.start.date();
    }
    if (appointment.end.date() > appointment.start.date() && appointment.end.time() == QTime(0, 0))
    {
        return appointment.end.date().addDays(-1);
    }
    return appointment.end.date();
}

bool appointmentOverlapsDate(const AppointmentDisplaySnapshot &appointment, const QDate &date)
{
    if (!date.isValid() || !appointment.start.date().isValid())
    {
        return false;
    }

    const QDate lastDate = appointmentDisplayEndDate(appointment);
    return appointment.start.date() <= date && (!lastDate.isValid() || lastDate >= date);
}

int appointmentStartMinutes(const AppointmentDisplaySnapshot &appointment, const QDate &date)
{
    if (date.isValid() && appointment.start.date().isValid() && appointment.start.date() < date)
    {
        return 0;
    }

    const QTime start = appointmentStartTime(appointment);
    return start.isValid() ? start.hour() * 60 + start.minute() : 0;
}

int appointmentEndMinutes(const AppointmentDisplaySnapshot &appointment, const QDate &date)
{
    if (date.isValid() && appointment.end.date().isValid() && appointment.end.date() > date)
    {
        return minutesPerDay;
    }

    const int startMinutes = appointmentStartMinutes(appointment, date);
    const QTime end = appointmentEndTime(appointment);
    const int endMinutes = end.isValid() ? end.hour() * 60 + end.minute() : startMinutes + 30;
    const int minimumEndMinutes = qMin(startMinutes + minimumDurationMinutes, minutesPerDay);
    return qBound(minimumEndMinutes, endMinutes, minutesPerDay);
}

QList<LaidOutAppointment> layoutAppointments(const QList<AppointmentTimelineRow> &appointments, const QDate &date)
{
    QList<LaidOutAppointment> sortedAppointments;
    sortedAppointments.reserve(appointments.size());
    for (const AppointmentTimelineRow &appointment : appointments)
    {
        LaidOutAppointment item;
        item.appointment = appointment;
        item.startMinutes = appointmentStartMinutes(appointment.display, date);
        item.endMinutes = appointmentEndMinutes(appointment.display, date);
        sortedAppointments.append(item);
    }
    std::stable_sort(sortedAppointments.begin(),
                     sortedAppointments.end(),
                     [](const LaidOutAppointment &left, const LaidOutAppointment &right) {
                         return left.startMinutes < right.startMinutes;
                     });

    QList<LaidOutAppointment> laidOut;
    QList<LaidOutAppointment> group;
    int groupEnd = -1;

    auto flushGroup = [&laidOut, &group]() {
        if (group.isEmpty())
        {
            return;
        }

        QVector<int> columnEnds;
        int maxColumns = 1;
        for (LaidOutAppointment &item : group)
        {
            int column = 0;
            while (column < columnEnds.size() && columnEnds.at(column) > item.startMinutes)
            {
                ++column;
            }
            if (column == columnEnds.size())
            {
                columnEnds.append(item.endMinutes);
            }
            else
            {
                columnEnds[column] = item.endMinutes;
            }
            item.column = column;
            maxColumns = qMax(maxColumns, columnEnds.size());
        }

        for (LaidOutAppointment &item : group)
        {
            item.columnCount = maxColumns;
            laidOut.append(item);
        }
        group.clear();
    };

    for (const LaidOutAppointment &item : std::as_const(sortedAppointments))
    {
        if (!group.isEmpty() && item.startMinutes >= groupEnd)
        {
            flushGroup();
            groupEnd = -1;
        }

        group.append(item);
        groupEnd = qMax(groupEnd, item.endMinutes);
    }
    flushGroup();

    return laidOut;
}

bool isMultiDayTimedAppointment(const AppointmentDisplaySnapshot &appointment)
{
    if (isFullDayAppointment(appointment) || !appointment.start.date().isValid())
    {
        return false;
    }

    const QDate displayEndDate = appointmentDisplayEndDate(appointment);
    return displayEndDate.isValid() && displayEndDate != appointment.start.date();
}

} // namespace

DayTimelineWidget::DayTimelineWidget(QWidget *parent)
    : QAbstractScrollArea(parent)
    , m_locale(QLocale::system())
{
    m_headerLabel = new QLabel(this);
    m_headerLabel->setAlignment(Qt::AlignCenter);
    m_headerLabel->setAutoFillBackground(true);
    QFont headerFont = m_headerLabel->font();
    headerFont.setBold(true);
    m_headerLabel->setFont(headerFont);
    setViewportMargins(0, headerHeight(), 0, 0);
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::StrongFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setBackgroundRole(QPalette::Base);
    viewport()->setAutoFillBackground(true);
    viewport()->setMouseTracking(true);
    verticalScrollBar()->setSingleStep(24);
    updateHeader();
}

void DayTimelineWidget::setCollectionSummaryProvider(CollectionSummaryProvider provider)
{
    m_collectionSummaryProvider = std::move(provider);
    for (AppointmentTimelineRow &row : m_appointments)
    {
        row.display = CalendarSnapshot::appointmentDisplaySnapshot(
            row.edit, collectionSummary(row.edit.ref.storage.collectionId));
    }
    viewport()->update();
}

void DayTimelineWidget::setAppointments(const QList<AppointmentOccurrence> &appointments)
{
    if (m_dragMode != DragMode::None)
    {
        m_dragMode = DragMode::None;
        m_dragAppointment = AppointmentOccurrence();
        m_dragOriginalStart = QTime();
        m_dragOriginalEnd = QTime();
        m_createStartTime = QTime();
        m_createEndTime = QTime();
        m_dragStartY = 0;
        viewport()->unsetCursor();
    }

    m_appointments = appointmentRows(appointments, m_collectionSummaryProvider);
    bool selectedStillVisible = false;
    for (const AppointmentTimelineRow &appointment : m_appointments)
    {
        if (sameAppointment(appointment.edit, m_selectedAppointment))
        {
            selectedStillVisible = true;
            break;
        }
    }
    if (!selectedStillVisible)
    {
        m_selectedAppointment = AppointmentOccurrence();
    }
    updateScrollBars();
    viewport()->update();
}

void DayTimelineWidget::setDate(const QDate &date)
{
    if (m_date == date)
    {
        return;
    }

    m_date = date;
    updateHeader();
    viewport()->update();
}

CollectionSummary DayTimelineWidget::collectionSummary(const QString &collectionId) const
{
    return m_collectionSummaryProvider ? m_collectionSummaryProvider(collectionId)
                                       : CollectionSummary{collectionId, {}, {}, false};
}

void DayTimelineWidget::setLocale(const QLocale &locale)
{
    m_locale = locale;
    updateHeader();
    viewport()->update();
}

void DayTimelineWidget::setDayViewTimeRange(int startHour, int finishHour)
{
    const int boundedStart = qBound(0, startHour, 23);
    const int boundedFinish = qBound(boundedStart + 1, finishHour, 24);
    if (m_dayViewStartHour == boundedStart && m_dayViewFinishHour == boundedFinish)
    {
        return;
    }

    m_dayViewStartHour = boundedStart;
    m_dayViewFinishHour = boundedFinish;
    m_initialScrollApplied = false;
    updateScrollBars();
    viewport()->update();
}

AppointmentOccurrence DayTimelineWidget::selectedAppointment() const
{
    return CalendarSnapshot::cloneAppointmentOccurrence(m_selectedAppointment);
}

bool DayTimelineWidget::selectAppointment(const AppointmentOccurrence &appointment)
{
    for (const AppointmentTimelineRow &candidate : std::as_const(m_appointments))
    {
        if (!sameAppointment(candidate.edit, appointment))
        {
            continue;
        }

        m_selectedAppointment = CalendarSnapshot::cloneAppointmentOccurrence(candidate.edit);
        const int scrollTarget = qMax(0, timeToY(appointmentStartTime(candidate.display)) - viewport()->height() / 4);
        verticalScrollBar()->setValue(scrollTarget);
        viewport()->update();
        Q_EMIT appointmentSelected(CalendarSnapshot::cloneAppointmentOccurrence(m_selectedAppointment));
        return true;
    }

    return false;
}

void DayTimelineWidget::clearSelection()
{
    m_selectedAppointment = AppointmentOccurrence();
    viewport()->update();
}

void DayTimelineWidget::contextMenuEvent(QContextMenuEvent *event)
{
    const QPoint point(event->pos().x(), event->pos().y() + verticalScrollBar()->value());
    for (const PaintedAppointment &painted : std::as_const(m_paintedAppointments))
    {
        if (!painted.rect.contains(point))
        {
            continue;
        }

        m_selectedAppointment = CalendarSnapshot::cloneAppointmentOccurrence(painted.appointment.edit);
        Q_EMIT appointmentSelected(CalendarSnapshot::cloneAppointmentOccurrence(m_selectedAppointment));
        viewport()->update();
        Q_EMIT contextMenuRequested(CalendarSnapshot::cloneAppointmentOccurrence(painted.appointment.edit),
                                    appointmentStartTime(painted.appointment.display),
                                    appointmentEndTime(painted.appointment.display),
                                    event->globalPos());
        event->accept();
        return;
    }

    const int rangeStart = effectiveStartMinutes();
    const int rangeEnd = effectiveEndMinutes();
    const int startMinutes = qBound(rangeStart, yToMinutes(point.y()), rangeEnd - minimumDurationMinutes);
    const QTime startTime = minutesToTime(startMinutes);
    const QTime endTime = minutesToTime(qMin(rangeEnd, startMinutes + 60));
    m_selectedAppointment = AppointmentOccurrence();
    viewport()->update();
    Q_EMIT appointmentSelected(AppointmentOccurrence());
    Q_EMIT contextMenuRequested(AppointmentOccurrence(), startTime, endTime, event->globalPos());
    event->accept();
}

void DayTimelineWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_dragMode != DragMode::None)
    {
        return;
    }

    const QPoint point(event->pos().x(), event->pos().y() + verticalScrollBar()->value());
    for (const PaintedAppointment &painted : std::as_const(m_paintedAppointments))
    {
        if (painted.rect.contains(point))
        {
            Q_EMIT appointmentActivated(CalendarSnapshot::cloneAppointmentOccurrence(painted.appointment.edit));
            return;
        }
    }

    QAbstractScrollArea::mouseDoubleClickEvent(event);
}

void DayTimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint point(event->pos().x(), event->pos().y() + verticalScrollBar()->value());
    if (m_dragMode == DragMode::None)
    {
        DragMode hoverMode = DragMode::None;
        for (const PaintedAppointment &painted : std::as_const(m_paintedAppointments))
        {
            hoverMode = dragModeAt(painted, point);
            if (hoverMode != DragMode::None)
            {
                break;
            }
        }

        if (hoverMode == DragMode::ResizeStart || hoverMode == DragMode::ResizeEnd)
        {
            viewport()->setCursor(Qt::SizeVerCursor);
        }
        else if (hoverMode == DragMode::Move)
        {
            viewport()->setCursor(Qt::OpenHandCursor);
        }
        else
        {
            viewport()->unsetCursor();
        }
        QAbstractScrollArea::mouseMoveEvent(event);
        return;
    }

    if (m_dragMode == DragMode::Create)
    {
        const int anchorMinutes = timeToMinutes(m_dragOriginalStart);
        const int currentMinutes = yToMinutes(point.y());
        int startMinutes = qMin(anchorMinutes, currentMinutes);
        int endMinutes = qMax(anchorMinutes, currentMinutes);
        if (endMinutes - startMinutes < minimumDurationMinutes)
        {
            if (currentMinutes < anchorMinutes)
            {
                startMinutes = qMax(effectiveStartMinutes(), anchorMinutes - minimumDurationMinutes);
                endMinutes = anchorMinutes;
            }
            else
            {
                startMinutes = anchorMinutes;
                endMinutes = qMin(effectiveEndMinutes(), anchorMinutes + minimumDurationMinutes);
            }
        }
        m_createStartTime = minutesToTime(
            qBound(effectiveStartMinutes(), startMinutes, effectiveEndMinutes() - minimumDurationMinutes));
        m_createEndTime = minutesToTime(
            qBound(timeToMinutes(m_createStartTime) + minimumDurationMinutes, endMinutes, effectiveEndMinutes()));
        viewport()->update();
        return;
    }

    const int deltaMinutes = snapMinutes(qRound((point.y() - m_dragStartY) * 60.0 / hourHeight()));
    int startMinutes = timeToMinutes(m_dragOriginalStart);
    int endMinutes = timeToMinutes(m_dragOriginalEnd);

    if (m_dragMode == DragMode::Move)
    {
        const int duration = endMinutes - startMinutes;
        startMinutes = qBound(effectiveStartMinutes(), startMinutes + deltaMinutes, effectiveEndMinutes() - duration);
        endMinutes = startMinutes + duration;
    }
    else if (m_dragMode == DragMode::ResizeStart)
    {
        startMinutes =
            qBound(effectiveStartMinutes(), startMinutes + deltaMinutes, endMinutes - minimumDurationMinutes);
    }
    else if (m_dragMode == DragMode::ResizeEnd)
    {
        endMinutes = qBound(startMinutes + minimumDurationMinutes, endMinutes + deltaMinutes, effectiveEndMinutes());
    }

    updateAppointmentPreview(m_dragAppointment, minutesToTime(startMinutes), minutesToTime(endMinutes));
}

void DayTimelineWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mousePressEvent(event);
        return;
    }

    const QPoint point(event->pos().x(), event->pos().y() + verticalScrollBar()->value());
    for (const PaintedAppointment &painted : std::as_const(m_paintedAppointments))
    {
        const DragMode mode = dragModeAt(painted, point);
        if (mode == DragMode::None)
        {
            continue;
        }

        m_selectedAppointment = CalendarSnapshot::cloneAppointmentOccurrence(painted.appointment.edit);
        Q_EMIT appointmentSelected(CalendarSnapshot::cloneAppointmentOccurrence(m_selectedAppointment));
        if (isMultiDayTimedAppointment(painted.appointment.display))
        {
            viewport()->update();
            event->accept();
            return;
        }

        m_dragMode = mode;
        m_dragAppointment = CalendarSnapshot::cloneAppointmentOccurrence(painted.appointment.edit);
        m_dragOriginalStart = appointmentStartTime(painted.appointment.display);
        m_dragOriginalEnd = appointmentEndTime(painted.appointment.display);
        if (!m_dragOriginalEnd.isValid() || m_dragOriginalEnd <= m_dragOriginalStart)
        {
            m_dragOriginalEnd = m_dragOriginalStart.addSecs(minimumDurationMinutes * 60);
        }
        m_dragStartY = point.y();
        viewport()->setCursor(mode == DragMode::Move ? Qt::ClosedHandCursor : Qt::SizeVerCursor);
        event->accept();
        return;
    }

    m_selectedAppointment = AppointmentOccurrence();
    Q_EMIT appointmentSelected(AppointmentOccurrence());
    if (point.x() >= labelWidth && point.y() >= topPadding && point.y() <= timelineHeight() - bottomPadding)
    {
        const int startMinutes =
            qBound(effectiveStartMinutes(), yToMinutes(point.y()), effectiveEndMinutes() - minimumDurationMinutes);
        m_dragMode = DragMode::Create;
        m_dragOriginalStart = minutesToTime(startMinutes);
        m_dragOriginalEnd = minutesToTime(startMinutes + minimumDurationMinutes);
        m_createStartTime = m_dragOriginalStart;
        m_createEndTime = m_dragOriginalEnd;
        m_dragStartY = point.y();
        viewport()->setCursor(Qt::CrossCursor);
        viewport()->update();
        event->accept();
        return;
    }

    QAbstractScrollArea::mousePressEvent(event);
}

void DayTimelineWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_dragMode == DragMode::None)
    {
        QAbstractScrollArea::mouseReleaseEvent(event);
        return;
    }

    if (m_dragMode == DragMode::Create)
    {
        const QTime startTime = m_createStartTime;
        const QTime endTime = m_createEndTime;
        m_dragMode = DragMode::None;
        m_createStartTime = QTime();
        m_createEndTime = QTime();
        viewport()->unsetCursor();
        viewport()->update();
        if (startTime.isValid() && endTime.isValid() && startTime < endTime)
        {
            Q_EMIT appointmentCreationRequested(startTime, endTime);
        }
        event->accept();
        return;
    }

    const QTime startTime = appointmentStartTime(m_dragAppointment);
    const QTime endTime = appointmentEndTime(m_dragAppointment);
    const AppointmentOccurrence appointment = CalendarSnapshot::cloneAppointmentOccurrence(m_dragAppointment);
    m_dragMode = DragMode::None;
    viewport()->unsetCursor();

    if (startTime.isValid() && endTime.isValid() && startTime < endTime &&
        (startTime != m_dragOriginalStart || endTime != m_dragOriginalEnd))
    {
        Q_EMIT appointmentTimeChangeRequested(appointment, startTime, endTime);
    }
    else
    {
        viewport()->update();
    }
    event->accept();
}

void DayTimelineWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QPalette pal = palette();
    const QColor background = pal.color(QPalette::Window);
    const QColor base = pal.color(QPalette::Base);
    const QColor grid = pal.color(QPalette::Mid);
    const QColor lightGrid = pal.color(QPalette::Light);
    const QColor text = pal.color(QPalette::Text);
    const int scroll = verticalScrollBar()->value();
    const int width = viewport()->width();
    const int gridLeft = labelWidth;
    const int gridRight = qMax(gridLeft, width - rightPadding);

    painter.fillRect(viewport()->rect(), base);
    painter.translate(0, -scroll);

    const int firstMinute = effectiveStartMinutes();
    const int lastMinute = effectiveEndMinutes();
    painter.fillRect(0, 0, labelWidth, timelineHeight(), background);
    painter.fillRect(gridLeft, 0, gridRight - gridLeft, timelineHeight(), background);

    painter.setFont(font());
    for (int minute = firstMinute; minute <= lastMinute; minute += 60)
    {
        const int y = timeToYMinutes(minute);
        painter.setPen(grid);
        painter.drawLine(gridLeft, y, gridRight, y);

        if (minute + 30 < lastMinute)
        {
            painter.setPen(lightGrid);
            painter.setPen(QPen(lightGrid, 1, Qt::DotLine));
            painter.drawLine(gridLeft, y + hourHeight() / 2, gridRight, y + hourHeight() / 2);
        }

        if (minute < minutesPerDay)
        {
            painter.setPen(text);
            const QString time = m_locale.toString(minutesToTime(minute), QLocale::ShortFormat);
            painter.drawText(QRect(0, y - fontMetrics().height() / 2, labelWidth - 4, fontMetrics().height() + 2),
                             Qt::AlignRight | Qt::AlignVCenter,
                             time);
        }
    }

    if (m_dragMode == DragMode::Create && m_createStartTime.isValid() && m_createEndTime.isValid())
    {
        const QRect createRect(
            gridLeft + 4,
            timeToY(m_createStartTime) + 2,
            qMax(40, gridRight - gridLeft - 9),
            qMax(fontMetrics().height() + 8, timeToY(m_createEndTime) - timeToY(m_createStartTime) - 4));
        painter.setPen(QPen(pal.color(QPalette::Highlight), 1, Qt::DashLine));
        painter.setBrush(CollectionUiUtils::blended(pal.color(QPalette::Highlight), base, 0.78));
        painter.drawRect(createRect.adjusted(0, 0, -1, -1));
        painter.setPen(text);
        const QString text = tr("New appointment");
        painter.drawText(createRect.adjusted(6, 1, -6, -1),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(text, Qt::ElideRight, createRect.width() - 12));
    }

    m_paintedAppointments.clear();
    const QList<AppointmentTimelineRow> appointments = timedAppointments();
    const QList<LaidOutAppointment> laidOutAppointments = layoutAppointments(appointments, m_date);
    for (const LaidOutAppointment &laidOut : laidOutAppointments)
    {
        const AppointmentTimelineRow &appointment = laidOut.appointment;
        const int y1 = timeToYMinutes(laidOut.startMinutes);
        const int y2 = qMax(y1 + fontMetrics().height() + 8, timeToYMinutes(laidOut.endMinutes));
        const int horizontalGap = laidOut.columnCount > 1 ? 3 : 0;
        const int availableWidth = qMax(40, gridRight - gridLeft - 9);
        const int columnWidth =
            qMax(36, (availableWidth - horizontalGap * (laidOut.columnCount - 1)) / laidOut.columnCount);
        const int x = gridLeft + 4 + laidOut.column * (columnWidth + horizontalGap);
        const int width = laidOut.column == laidOut.columnCount - 1 ? gridRight - x - 5 : columnWidth;
        const QRect rect(x, y1 + 2, qMax(36, width), y2 - y1 - 4);

        const QColor color = appointmentColor(appointment.display);
        const bool completed = appointment.display.completed;
        const bool selected = sameAppointment(appointment.edit, m_selectedAppointment);
        const QColor border = completed ? pal.color(QPalette::Mid) : color.darker(135);
        painter.setPen(QPen(selected ? pal.color(QPalette::Highlight) : border, selected ? 2 : 1));
        painter.setBrush(CollectionUiUtils::blended(color, base, completed ? 0.86 : 0.68));
        painter.drawRect(rect.adjusted(0, 0, -1, -1));

        const QRect textRect = rect.adjusted(6, 3, -6, -3);
        QFont titleFont = painter.font();
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(completed ? pal.color(QPalette::Disabled, QPalette::Text) : text);
        const int lineHeight = painter.fontMetrics().height();
        painter.drawText(
            QRect(textRect.left(), textRect.top(), textRect.width(), lineHeight),
            Qt::AlignLeft | Qt::AlignVCenter,
            painter.fontMetrics().elidedText(appointmentText(appointment.display), Qt::ElideRight, textRect.width()));

        QFont timeFont = painter.font();
        timeFont.setBold(false);
        painter.setFont(timeFont);
        if (textRect.height() >= lineHeight * 2)
        {
            painter.drawText(QRect(textRect.left(), textRect.top() + lineHeight, textRect.width(), lineHeight),
                             Qt::AlignLeft | Qt::AlignVCenter,
                             painter.fontMetrics().elidedText(
                                 appointmentTimeText(appointment.display), Qt::ElideRight, textRect.width()));
        }
        m_paintedAppointments.append({rect, appointment});
    }

    if (m_date == QDate::currentDate() && timeToMinutes(QTime::currentTime()) >= firstMinute &&
        timeToMinutes(QTime::currentTime()) <= lastMinute)
    {
        const int nowY = timeToY(QTime::currentTime());
        const QColor nowColor = pal.color(QPalette::Highlight);
        QColor nowLine = nowColor;
        nowLine.setAlpha(190);
        painter.setPen(Qt::NoPen);
        painter.setBrush(nowLine);
        const int markerLeft = gridLeft;
        const int markerTip = gridLeft + 10;
        const QPolygon marker({QPoint(markerLeft, nowY - 6), QPoint(markerLeft, nowY + 6), QPoint(markerTip, nowY)});
        painter.drawPolygon(marker);
        painter.setPen(QPen(nowLine, 2));
        painter.drawLine(markerTip, nowY, gridRight, nowY);
    }
}

void DayTimelineWidget::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateHeader();
    updateScrollBars();
    if (!m_initialScrollApplied && verticalScrollBar()->maximum() > 0)
    {
        verticalScrollBar()->setValue(
            qMin(verticalScrollBar()->maximum(), timeToYMinutes(configuredStartMinutes()) - topPadding));
        m_initialScrollApplied = true;
    }
}

int DayTimelineWidget::hourHeight() const
{
    return qMax(48, fontMetrics().height() * 3);
}

int DayTimelineWidget::timelineHeight() const
{
    return topPadding + qRound((effectiveEndMinutes() - effectiveStartMinutes()) * hourHeight() / 60.0) + bottomPadding;
}

int DayTimelineWidget::timeToY(const QTime &time) const
{
    const QTime validTime = time.isValid() ? time : QTime(0, 0);
    const int minutes = validTime.hour() * 60 + validTime.minute();
    return timeToYMinutes(minutes);
}

int DayTimelineWidget::timeToYMinutes(int minutes) const
{
    const int bounded = qBound(effectiveStartMinutes(), minutes, effectiveEndMinutes());
    return topPadding + qRound((bounded - effectiveStartMinutes()) * hourHeight() / 60.0);
}

int DayTimelineWidget::yToMinutes(int y) const
{
    const int minutes = effectiveStartMinutes() + qRound((y - topPadding) * 60.0 / hourHeight());
    return qBound(effectiveStartMinutes(), snapMinutes(minutes), effectiveEndMinutes());
}

int DayTimelineWidget::timeToMinutes(const QTime &time) const
{
    const QTime validTime = time.isValid() ? time : QTime(0, 0);
    return validTime.hour() * 60 + validTime.minute();
}

int DayTimelineWidget::configuredStartMinutes() const
{
    return qBound(0, m_dayViewStartHour, 23) * 60;
}

int DayTimelineWidget::configuredEndMinutes() const
{
    return qBound(m_dayViewStartHour + 1, m_dayViewFinishHour, 24) * 60;
}

int DayTimelineWidget::effectiveStartMinutes() const
{
    int start = configuredStartMinutes();
    for (const AppointmentTimelineRow &appointment : timedAppointments())
    {
        start = qMin(start, roundedDownHour(appointmentStartMinutes(appointment.display, m_date)));
    }
    return qBound(0, start, minutesPerDay - minimumDurationMinutes);
}

int DayTimelineWidget::effectiveEndMinutes() const
{
    int end = configuredEndMinutes();
    for (const AppointmentTimelineRow &appointment : timedAppointments())
    {
        end = qMax(end, roundedUpHour(appointmentEndMinutes(appointment.display, m_date)));
    }
    return qBound(effectiveStartMinutes() + minimumDurationMinutes, end, minutesPerDay);
}

int DayTimelineWidget::snapMinutes(int minutes) const
{
    return qRound(minutes / static_cast<qreal>(snapIntervalMinutes)) * snapIntervalMinutes;
}

QTime DayTimelineWidget::minutesToTime(int minutes) const
{
    const int bounded = qBound(0, minutes, minutesPerDay);
    if (bounded == minutesPerDay)
    {
        return QTime(23, 59, 59);
    }
    return QTime(bounded / 60, bounded % 60);
}

DayTimelineWidget::DragMode DayTimelineWidget::dragModeAt(const PaintedAppointment &painted, const QPoint &point) const
{
    if (!painted.rect.contains(point))
    {
        return DragMode::None;
    }
    if (point.y() <= painted.rect.top() + resizeMargin)
    {
        return DragMode::ResizeStart;
    }
    if (point.y() >= painted.rect.bottom() - resizeMargin)
    {
        return DragMode::ResizeEnd;
    }
    return DragMode::Move;
}

bool DayTimelineWidget::sameAppointment(const AppointmentOccurrence &first, const AppointmentOccurrence &second) const
{
    if (first.ref.storage.href.isEmpty() || second.ref.storage.href.isEmpty())
    {
        return false;
    }
    return first.ref.storage.collectionId == second.ref.storage.collectionId &&
           first.ref.storage.href == second.ref.storage.href && first.ref.uid == second.ref.uid &&
           first.start == second.start && first.ref.recurrenceId == second.ref.recurrenceId;
}

void DayTimelineWidget::updateAppointmentPreview(const AppointmentOccurrence &appointment,
                                                 const QTime &startTime,
                                                 const QTime &endTime)
{
    for (AppointmentTimelineRow &candidate : m_appointments)
    {
        if (!sameAppointment(candidate.edit, appointment))
        {
            continue;
        }
        candidate.display.start.setTime(startTime);
        candidate.display.end.setTime(endTime);
        candidate.edit.start.setTime(startTime);
        candidate.edit.end.setTime(endTime);
        m_dragAppointment.start.setTime(startTime);
        m_dragAppointment.end.setTime(endTime);
        viewport()->update();
        return;
    }
}

QColor DayTimelineWidget::appointmentColor(const AppointmentDisplaySnapshot &appointment) const
{
    return CollectionUiUtils::colorOrDefault(appointment.collection.color, palette().color(QPalette::Highlight));
}

QString DayTimelineWidget::appointmentText(const AppointmentDisplaySnapshot &appointment) const
{
    QString summary = appointment.summary.trimmed();
    if (summary.isEmpty())
    {
        summary = tr("Untitled");
    }

    return summary;
}

QString DayTimelineWidget::appointmentTimeText(const AppointmentDisplaySnapshot &appointment) const
{
    return QStringLiteral("%1 - %2").arg(m_locale.toString(appointmentStartTime(appointment), QLocale::ShortFormat),
                                         m_locale.toString(appointmentEndTime(appointment), QLocale::ShortFormat));
}

QList<AppointmentTimelineRow> DayTimelineWidget::timedAppointments() const
{
    QList<AppointmentTimelineRow> appointments;
    for (const AppointmentTimelineRow &appointment : m_appointments)
    {
        if (isFullDayAppointment(appointment.display))
        {
            continue;
        }
        if (m_date.isValid() && !appointmentOverlapsDate(appointment.display, m_date))
        {
            continue;
        }
        appointments.append(appointment);
    }

    std::sort(appointments.begin(),
              appointments.end(),
              [](const AppointmentTimelineRow &first, const AppointmentTimelineRow &second) {
                  return appointmentStartTime(first.display) < appointmentStartTime(second.display);
              });
    return appointments;
}

int DayTimelineWidget::headerHeight() const
{
    return fontMetrics().height() + 12;
}

void DayTimelineWidget::updateHeader()
{
    if (!m_headerLabel)
    {
        return;
    }

    const int height = headerHeight();
    if (viewportMargins().top() != height)
    {
        setViewportMargins(0, height, 0, 0);
    }

    const QRect viewportRect = viewport()->geometry();
    m_headerLabel->setGeometry(labelWidth, 0, qMax(0, viewportRect.width() - labelWidth), height);
    m_headerLabel->setText(m_date.isValid() ? m_locale.toString(m_date, QStringLiteral("dddd, MMMM d, yyyy"))
                                            : QString());
    m_headerLabel->raise();
}

void DayTimelineWidget::updateScrollBars()
{
    const int max = qMax(0, timelineHeight() - viewport()->height());
    verticalScrollBar()->setRange(0, max);
    verticalScrollBar()->setPageStep(viewport()->height());
}
