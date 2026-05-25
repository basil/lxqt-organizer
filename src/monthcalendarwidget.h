#ifndef MONTHCALENDARWIDGET_H
#define MONTHCALENDARWIDGET_H

#include <QCalendarWidget>
#include <QHash>

class MonthCalendarWidget : public QCalendarWidget
{
    Q_OBJECT

public:
    struct DateIndicator
    {
        int normalCount = 0;
        int holidayCount = 0;

        bool operator==(const DateIndicator &other) const
        {
            return normalCount == other.normalCount && holidayCount == other.holidayCount;
        }
    };

    explicit MonthCalendarWidget(QWidget *parent = nullptr);

    void setDateIndicators(const QHash<QDate, DateIndicator> &indicators);

Q_SIGNALS:
    void dateContextMenuRequested(const QDate &date, const QPoint &globalPos);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintCell(QPainter *painter, const QRect &rect, QDate date) const override;
    void showEvent(QShowEvent *event) override;

private:
    QDate dateForCell(int row, int column) const;
    void installCalendarViewEventFilters();

    QHash<QDate, DateIndicator> m_indicators;
    bool m_contextMenuOpenedOnPress = false;
};

#endif // MONTHCALENDARWIDGET_H
