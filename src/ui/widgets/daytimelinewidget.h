#ifndef DAYTIMELINEWIDGET_H
#define DAYTIMELINEWIDGET_H

#include "calendarsnapshot.h"

#include <QAbstractScrollArea>
#include <QDate>
#include <QList>
#include <QLocale>
#include <QRect>
#include <QTime>

#include <functional>

class QLabel;

struct EventTimelineRow
{
    EventDisplaySnapshot display;
    EventOccurrence edit;
};

class DayTimelineWidget : public QAbstractScrollArea
{
    Q_OBJECT

public:
    using CollectionSummaryProvider = std::function<CollectionSummary(const QString &)>;

    explicit DayTimelineWidget(QWidget *parent = nullptr);

    void setCollectionSummaryProvider(CollectionSummaryProvider provider);
    void setEvents(const QList<EventOccurrence> &events);
    void setDate(const QDate &date);
    void setLocale(const QLocale &locale);
    void setDayViewTimeRange(int startHour, int finishHour);
    EventOccurrence selectedEvent() const;
    bool selectEvent(const EventOccurrence &event);
    void clearSelection();

Q_SIGNALS:
    void eventActivated(const EventOccurrence &event);
    void eventSelected(const EventOccurrence &event);
    void contextMenuRequested(const EventOccurrence &event,
                              const QTime &startTime,
                              const QTime &endTime,
                              const QPoint &globalPos);
    void eventTimeChangeRequested(const EventOccurrence &event,
                                        const QTime &startTime,
                                        const QTime &endTime);
    void eventCreationRequested(const QTime &startTime, const QTime &endTime);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    enum class DragMode
    {
        None,
        Move,
        ResizeStart,
        ResizeEnd,
        Create
    };

    struct PaintedEvent
    {
        QRect rect;
        EventTimelineRow event;
    };

    int hourHeight() const;
    int timelineHeight() const;
    int timeToY(const QTime &time) const;
    int timeToYMinutes(int minutes) const;
    int yToMinutes(int y) const;
    int timeToMinutes(const QTime &time) const;
    int configuredStartMinutes() const;
    int configuredEndMinutes() const;
    int effectiveStartMinutes() const;
    int effectiveEndMinutes() const;
    int snapMinutes(int minutes) const;
    QTime minutesToTime(int minutes) const;
    DragMode dragModeAt(const PaintedEvent &painted, const QPoint &point) const;
    bool sameEvent(const EventOccurrence &first, const EventOccurrence &second) const;
    void
    updateEventPreview(const EventOccurrence &event, const QTime &startTime, const QTime &endTime);
    QColor eventColor(const EventDisplaySnapshot &event) const;
    QString eventText(const EventDisplaySnapshot &event) const;
    QString eventTimeText(const EventDisplaySnapshot &event) const;
    QList<EventTimelineRow> timedEvents() const;
    int headerHeight() const;
    void updateHeader();
    void updateScrollBars();
    CollectionSummary collectionSummary(const QString &collectionId) const;

    QList<EventTimelineRow> m_events;
    mutable QList<PaintedEvent> m_paintedEvents;
    QDate m_date;
    QLocale m_locale;
    int m_dayViewStartHour = 0;
    int m_dayViewFinishHour = 24;
    DragMode m_dragMode = DragMode::None;
    EventOccurrence m_dragEvent;
    EventOccurrence m_selectedEvent;
    QTime m_dragOriginalStart;
    QTime m_dragOriginalEnd;
    int m_dragStartY = 0;
    QTime m_createStartTime;
    QTime m_createEndTime;
    bool m_initialScrollApplied = false;
    QLabel *m_headerLabel = nullptr;
    CollectionSummaryProvider m_collectionSummaryProvider;
};

#endif // DAYTIMELINEWIDGET_H
