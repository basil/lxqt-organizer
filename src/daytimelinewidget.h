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

struct AppointmentTimelineRow
{
    AppointmentDisplaySnapshot display;
    AppointmentOccurrence edit;
};

class DayTimelineWidget : public QAbstractScrollArea
{
    Q_OBJECT

public:
    using CollectionSummaryProvider = std::function<CollectionSummary(const QString &)>;

    explicit DayTimelineWidget(QWidget *parent = nullptr);

    void setCollectionSummaryProvider(CollectionSummaryProvider provider);
    void setAppointments(const QList<AppointmentOccurrence> &appointments);
    void setDate(const QDate &date);
    void setLocale(const QLocale &locale);
    void setDayViewTimeRange(int startHour, int finishHour);
    AppointmentOccurrence selectedAppointment() const;
    bool selectAppointment(const AppointmentOccurrence &appointment);
    void clearSelection();

Q_SIGNALS:
    void appointmentActivated(const AppointmentOccurrence &appointment);
    void appointmentSelected(const AppointmentOccurrence &appointment);
    void contextMenuRequested(const AppointmentOccurrence &appointment,
                              const QTime &startTime,
                              const QTime &endTime,
                              const QPoint &globalPos);
    void appointmentTimeChangeRequested(const AppointmentOccurrence &appointment,
                                        const QTime &startTime,
                                        const QTime &endTime);
    void appointmentCreationRequested(const QTime &startTime, const QTime &endTime);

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

    struct PaintedAppointment
    {
        QRect rect;
        AppointmentTimelineRow appointment;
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
    DragMode dragModeAt(const PaintedAppointment &painted, const QPoint &point) const;
    bool sameAppointment(const AppointmentOccurrence &first, const AppointmentOccurrence &second) const;
    void
    updateAppointmentPreview(const AppointmentOccurrence &appointment, const QTime &startTime, const QTime &endTime);
    QColor appointmentColor(const AppointmentDisplaySnapshot &appointment) const;
    QString appointmentText(const AppointmentDisplaySnapshot &appointment) const;
    QString appointmentTimeText(const AppointmentDisplaySnapshot &appointment) const;
    QList<AppointmentTimelineRow> timedAppointments() const;
    int headerHeight() const;
    void updateHeader();
    void updateScrollBars();
    CollectionSummary collectionSummary(const QString &collectionId) const;

    QList<AppointmentTimelineRow> m_appointments;
    mutable QList<PaintedAppointment> m_paintedAppointments;
    QDate m_date;
    QLocale m_locale;
    int m_dayViewStartHour = 0;
    int m_dayViewFinishHour = 24;
    DragMode m_dragMode = DragMode::None;
    AppointmentOccurrence m_dragAppointment;
    AppointmentOccurrence m_selectedAppointment;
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
