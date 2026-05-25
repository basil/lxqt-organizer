#ifndef INCIDENCEEDITORWIDGETS_H
#define INCIDENCEEDITORWIDGETS_H

#include "calendarrecurrence.h"

#include <QComboBox>
#include <QCheckBox>
#include <QDate>
#include <QDateEdit>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPoint>
#include <QSpinBox>
#include <QVector>
#include <QWidget>

class QKeyEvent;

class HighlightComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit HighlightComboBox(QWidget *parent = nullptr);

    CalendarUtils::HighlightMode mode() const;
    void setMode(CalendarUtils::HighlightMode mode);
};

class PriorityComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit PriorityComboBox(QWidget *parent = nullptr);

    int priority() const;
    void setPriority(int priority);

private:
    int m_priority = 5;
};

class TimeZoneComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit TimeZoneComboBox(QWidget *parent = nullptr);

    QString timeZoneId() const;
    void setTimeZoneId(const QString &timeZoneId);
};

class AlarmRulerWidget : public QWidget
{
    Q_OBJECT

public:
    explicit AlarmRulerWidget(QWidget *parent = nullptr);

    QList<int> alarmMinutes() const;
    void setAlarmMinutes(const QList<int> &minutes);

Q_SIGNALS:
    void alarmMinutesChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int valueAt(int x) const;
    int xForValue(int value) const;
    QRect rulerRect() const;
    QRect wellRect() const;
    QRect activeBand() const;
    QRect tabRect(int value, int y) const;
    int tabAt(const QPoint &position) const;
    int selectedIndex() const;
    void applyAlarmMinutes(const QList<int> &minutes, int preferredSelection = -1);
    void setActivePosition(const QPoint &position);
    void finishDrag();

    QList<int> m_alarmMinutes;
    QPoint m_pressPosition;
    int m_maxAlarmMinutes = 60;
    int m_selectedValue = -1;
    int m_activeIndex = -1;
    int m_activeValue = 0;
    bool m_activeValid = false;
    bool m_draggingNewTab = false;
    bool m_pressedSelectedTab = false;
    bool m_dragMoved = false;
};

class RecurrenceEditor : public QGroupBox
{
    Q_OBJECT

public:
    explicit RecurrenceEditor(QWidget *parent = nullptr);

    CalendarUtils::RecurrenceRule rule() const;
    void setRule(const CalendarUtils::RecurrenceRule &rule);
    void setAnchorDate(const QDate &date);
    void setDefaultEndDate(const QDate &date);
    void setWeekStart(int weekStart);

Q_SIGNALS:
    void recurrenceEdited();

private:
    void populate();
    void populateWeekdays();
    void populateMonths();
    void updateMonthlyPatternOptions();
    void updateListValidation();
    void updateIntegerListValidation(QLineEdit *lineEdit, int minimum, int maximum, const QString &baseToolTip) const;
    void updatePositionListValidation(QLineEdit *lineEdit, const QString &baseToolTip) const;
    void updateState();
    CalendarUtils::RecurrenceFrequency effectiveFrequency() const;

    QComboBox *m_frequencyCombo = nullptr;
    QSpinBox *m_intervalSpin = nullptr;
    QComboBox *m_unitCombo = nullptr;
    QWidget *m_weeklyDaysWidget = nullptr;
    QVector<QCheckBox *> m_weekdayChecks;
    QLabel *m_monthlyPatternLabel = nullptr;
    QComboBox *m_monthlyPatternCombo = nullptr;
    QLabel *m_yearlyMonthsLabel = nullptr;
    QWidget *m_yearlyMonthsWidget = nullptr;
    QVector<QCheckBox *> m_monthChecks;
    QLabel *m_yearlyDatesLabel = nullptr;
    QLineEdit *m_yearlyDatesLine = nullptr;
    QLabel *m_yearlyDaysLabel = nullptr;
    QLineEdit *m_yearlyDaysLine = nullptr;
    QLabel *m_yearlyPositionsLabel = nullptr;
    QLineEdit *m_yearlyPositionsLine = nullptr;
    QLabel *m_weekNumbersLabel = nullptr;
    QLineEdit *m_weekNumbersLine = nullptr;
    QLabel *m_setPositionsLabel = nullptr;
    QLineEdit *m_setPositionsLine = nullptr;
    QComboBox *m_endModeCombo = nullptr;
    QDateEdit *m_endDateEdit = nullptr;
    QSpinBox *m_countSpin = nullptr;
    QDate m_anchorDate;
    CalendarUtils::RecurrenceRule m_loadedRule;
    int m_weekStart = 1;
};

#endif // INCIDENCEEDITORWIDGETS_H
