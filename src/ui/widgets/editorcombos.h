#ifndef EDITORCOMBOS_H
#define EDITORCOMBOS_H

#include "highlightmode.h"

#include <QComboBox>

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

#endif // EDITORCOMBOS_H
