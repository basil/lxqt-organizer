#include "incidenceeditorwidgets.h"
#include "ui_recurrenceeditor.h"

#include "calendarutils.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include <QApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyleOption>
#include <QStringList>
#include <QTimeZone>

namespace {

constexpr int CustomFrequency = 4;
constexpr int ClearAlarmSelection = -2;
constexpr int DefaultAlarmRangeMinutes = 60;

int alarmTickStep(int maxMinutes, int targetTicks)
{
    const int steps[] = {1, 5, 10, 15, 30, 60, 120, 240, 360, 720, 1440, 2880, 10080};
    for (int step : steps)
    {
        if (maxMinutes / step <= targetTicks)
        {
            return step;
        }
    }
    return qMax(1, maxMinutes / qMax(1, targetTicks));
}

int frequencyValue(CalendarUtils::RecurrenceFrequency frequency)
{
    return static_cast<int>(frequency);
}

CalendarUtils::RecurrenceFrequency frequencyFromValue(int value)
{
    switch (value)
    {
    case 1:
        return CalendarUtils::RecurrenceFrequency::Weekly;
    case 2:
        return CalendarUtils::RecurrenceFrequency::Monthly;
    case 3:
        return CalendarUtils::RecurrenceFrequency::Yearly;
    case 0:
    default:
        return CalendarUtils::RecurrenceFrequency::Daily;
    }
}

QString ordinalText(int value)
{
    const int mod100 = value % 100;
    QString suffix = QStringLiteral("th");
    if (mod100 < 11 || mod100 > 13)
    {
        switch (value % 10)
        {
        case 1:
            suffix = QStringLiteral("st");
            break;
        case 2:
            suffix = QStringLiteral("nd");
            break;
        case 3:
            suffix = QStringLiteral("rd");
            break;
        default:
            break;
        }
    }
    return QString::number(value) + suffix;
}

int weekdayOrdinalInMonth(const QDate &date)
{
    return ((date.day() - 1) / 7) + 1;
}

int weekdayOrdinalFromEndOfMonth(const QDate &date)
{
    return ((date.daysInMonth() - date.day()) / 7) + 1;
}

int workdayOrdinalInMonth(const QDate &date)
{
    int count = 0;
    for (int day = 1; day <= date.day(); ++day)
    {
        const int weekday = QDate(date.year(), date.month(), day).dayOfWeek();
        if (weekday >= 1 && weekday <= 5)
        {
            ++count;
        }
    }
    return qMax(1, count);
}

int workdayOrdinalFromEndOfMonth(const QDate &date)
{
    int count = 0;
    for (int day = date.daysInMonth(); day >= date.day(); --day)
    {
        const int weekday = QDate(date.year(), date.month(), day).dayOfWeek();
        if (weekday >= 1 && weekday <= 5)
        {
            ++count;
        }
    }
    return qMax(1, count);
}

bool isWorkday(const QDate &date)
{
    return date.dayOfWeek() >= 1 && date.dayOfWeek() <= 5;
}

struct ParsedIntegerList
{
    QList<int> values;
    QStringList invalidTokens;
};

struct ParsedPositionList
{
    QList<CalendarUtils::MonthlyPosition> values;
    QStringList invalidTokens;
};

ParsedIntegerList parseIntegerList(const QString &text, int minimum, int maximum)
{
    ParsedIntegerList result;
    const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        const QString token = part.trimmed();
        bool ok = false;
        const int value = token.toInt(&ok);
        if (ok && value != 0 && value >= minimum && value <= maximum)
        {
            if (!result.values.contains(value))
            {
                result.values.append(value);
            }
        }
        else if (!token.isEmpty())
        {
            result.invalidTokens.append(token);
        }
    }
    std::sort(result.values.begin(), result.values.end());
    return result;
}

QList<int> integerListFromText(const QString &text, int minimum, int maximum)
{
    return parseIntegerList(text, minimum, maximum).values;
}

QString integerListText(const QList<int> &values)
{
    QStringList parts;
    for (int value : values)
    {
        parts.append(QString::number(value));
    }
    return parts.join(QStringLiteral(", "));
}

ParsedPositionList parsePositionList(const QString &text)
{
    ParsedPositionList result;
    const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        const QString token = part.trimmed();
        const QStringList values = token.split(QLatin1Char(':'));
        if (values.size() != 2)
        {
            if (!token.isEmpty())
            {
                result.invalidTokens.append(token);
            }
            continue;
        }

        bool ordinalOk = false;
        bool weekdayOk = false;
        const int ordinal = values.at(0).trimmed().toInt(&ordinalOk);
        const int weekday = values.at(1).trimmed().toInt(&weekdayOk);
        const CalendarUtils::MonthlyPosition position{ordinal, weekday};
        if (ordinalOk && weekdayOk && ordinal >= -53 && ordinal <= 53 && weekday >= 1 && weekday <= 7 &&
            !result.values.contains(position))
        {
            result.values.append(position);
        }
        else if (!token.isEmpty())
        {
            result.invalidTokens.append(token);
        }
    }
    std::sort(result.values.begin(), result.values.end(), [](const auto &left, const auto &right) {
        return left.ordinal == right.ordinal ? left.weekday < right.weekday : left.ordinal < right.ordinal;
    });
    return result;
}

QList<CalendarUtils::MonthlyPosition> positionListFromText(const QString &text)
{
    return parsePositionList(text).values;
}

QString positionListText(const QList<CalendarUtils::MonthlyPosition> &positions)
{
    QStringList parts;
    for (const CalendarUtils::MonthlyPosition &position : positions)
    {
        parts.append(QStringLiteral("%1:%2").arg(position.ordinal).arg(position.weekday));
    }
    return parts.join(QStringLiteral(", "));
}

} // namespace

HighlightComboBox::HighlightComboBox(QWidget *parent)
    : QComboBox(parent)
{
    addItem(tr("Always Highlight"), static_cast<int>(CalendarUtils::HighlightMode::Always));
    addItem(tr("Never Highlight"), static_cast<int>(CalendarUtils::HighlightMode::Never));
    addItem(tr("Highlight Future"), static_cast<int>(CalendarUtils::HighlightMode::Future));
    addItem(tr("Holiday"), static_cast<int>(CalendarUtils::HighlightMode::Holiday));
}

CalendarUtils::HighlightMode HighlightComboBox::mode() const
{
    return static_cast<CalendarUtils::HighlightMode>(currentData().toInt());
}

void HighlightComboBox::setMode(CalendarUtils::HighlightMode mode)
{
    const int index = findData(static_cast<int>(mode));
    if (index >= 0)
    {
        setCurrentIndex(index);
    }
}

PriorityComboBox::PriorityComboBox(QWidget *parent)
    : QComboBox(parent)
{
    addItem(tr("Low"), 9);
    addItem(tr("Medium"), 5);
    addItem(tr("High"), 1);
    setCurrentIndex(findData(m_priority));

    connect(
        this, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { m_priority = currentData().toInt(); });
}

int PriorityComboBox::priority() const
{
    return m_priority;
}

void PriorityComboBox::setPriority(int priority)
{
    const int index = findData(CalendarUtils::normalizedPriority(priority));
    if (index >= 0)
    {
        const QSignalBlocker blocker(this);
        setCurrentIndex(index);
    }
    m_priority = priority;
}

TimeZoneComboBox::TimeZoneComboBox(QWidget *parent)
    : QComboBox(parent)
{
    setEditable(true);
    setTimeZoneId(QString::fromUtf8(QTimeZone::systemTimeZoneId()));
}

QString TimeZoneComboBox::timeZoneId() const
{
    const QString id = currentText().trimmed();
    return id.isEmpty() ? QString::fromUtf8(QTimeZone::systemTimeZoneId()) : id;
}

void TimeZoneComboBox::setTimeZoneId(const QString &timeZoneId)
{
    const QString selected =
        timeZoneId.trimmed().isEmpty() ? QString::fromUtf8(QTimeZone::systemTimeZoneId()) : timeZoneId.trimmed();

    const QSignalBlocker blocker(this);
    clear();
    addItem(selected);

    QList<QByteArray> zoneIds = QTimeZone::availableTimeZoneIds();
    std::sort(zoneIds.begin(), zoneIds.end());
    for (const QByteArray &zoneId : zoneIds)
    {
        const QString text = QString::fromUtf8(zoneId);
        if (text != selected)
        {
            addItem(text);
        }
    }
    setCurrentText(selected);
}

AlarmRulerWidget::AlarmRulerWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(112);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setToolTip(tr("Drag from the well to add an alarm. Use Ctrl+Left or Ctrl+Right to select an alarm, arrow keys to "
                  "adjust it, and Delete to remove it."));
    setAccessibleName(tr("Alarm times"));
    setAccessibleDescription(tr("Alarm offsets in minutes before the appointment."));
}

QList<int> AlarmRulerWidget::alarmMinutes() const
{
    return m_alarmMinutes;
}

void AlarmRulerWidget::setAlarmMinutes(const QList<int> &minutes)
{
    applyAlarmMinutes(minutes);
}

void AlarmRulerWidget::applyAlarmMinutes(const QList<int> &minutes, int preferredSelection)
{
    QList<int> normalized;
    int maxMinute = DefaultAlarmRangeMinutes;
    for (int minute : minutes)
    {
        if (minute < 0)
        {
            continue;
        }
        maxMinute = qMax(maxMinute, minute);
        if (!normalized.contains(minute))
        {
            normalized.append(minute);
        }
    }
    std::sort(normalized.begin(), normalized.end());
    m_maxAlarmMinutes = maxMinute;

    int nextSelectedValue = -1;
    if (preferredSelection == ClearAlarmSelection)
    {
        nextSelectedValue = -1;
    }
    else if (normalized.contains(preferredSelection))
    {
        nextSelectedValue = preferredSelection;
    }
    else if (normalized.contains(m_selectedValue))
    {
        nextSelectedValue = m_selectedValue;
    }
    else if (!normalized.isEmpty())
    {
        nextSelectedValue = normalized.constFirst();
    }

    const bool minutesChanged = m_alarmMinutes != normalized;
    const bool selectionChanged = m_selectedValue != nextSelectedValue;
    m_alarmMinutes = normalized;
    m_selectedValue = nextSelectedValue;
    if (minutesChanged || selectionChanged)
    {
        update();
    }
    if (minutesChanged)
    {
        Q_EMIT alarmMinutesChanged();
    }
}

QRect AlarmRulerWidget::rulerRect() const
{
    const int left = 32;
    const int rightMargin = 66;
    const int y = 54;
    return QRect(left, y, qMax(120, width() - left - rightMargin), 1);
}

QRect AlarmRulerWidget::wellRect() const
{
    const QRect ruler = rulerRect();
    return QRect(ruler.right() + 12, ruler.top() - 22, 40, 28);
}

QRect AlarmRulerWidget::activeBand() const
{
    const QRect ruler = rulerRect();
    return QRect(ruler.left(), ruler.top() + 2, ruler.width(), 22);
}

int AlarmRulerWidget::xForValue(int value) const
{
    const QRect ruler = rulerRect();
    return ruler.left() + qRound((qBound(0, value, m_maxAlarmMinutes) / double(m_maxAlarmMinutes)) * ruler.width());
}

int AlarmRulerWidget::valueAt(int x) const
{
    const QRect ruler = rulerRect();
    const double fraction = double(qBound(ruler.left(), x, ruler.right()) - ruler.left()) / ruler.width();
    return qBound(0, qRound(fraction * m_maxAlarmMinutes), m_maxAlarmMinutes);
}

QRect AlarmRulerWidget::tabRect(int value, int y) const
{
    const int x = xForValue(value);
    return QRect(x - 8, y, 16, 13);
}

int AlarmRulerWidget::tabAt(const QPoint &position) const
{
    for (int i = m_alarmMinutes.size() - 1; i >= 0; --i)
    {
        if (tabRect(m_alarmMinutes.at(i), rulerRect().top() + 5).adjusted(-2, -3, 2, 5).contains(position))
        {
            return i;
        }
    }
    return -1;
}

int AlarmRulerWidget::selectedIndex() const
{
    return m_alarmMinutes.indexOf(m_selectedValue);
}

void AlarmRulerWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QStyleOption option;
    option.initFrom(this);
    QPainter painter(this);
    style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, this);

    const QPalette pal = palette();
    const QColor lineColor = pal.color(QPalette::WindowText);
    const QColor mutedColor = pal.color(QPalette::Disabled, QPalette::WindowText);
    const QColor highlightColor = pal.color(QPalette::Highlight);
    const QRect ruler = rulerRect();
    const QFontMetrics fm(font());

    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(lineColor);
    painter.drawText(ruler.left(), height() - 14, tr("Alarms (in minutes)"));

    const int targetMajorTicks = qMax(2, ruler.width() / 56);
    const int majorStep = alarmTickStep(m_maxAlarmMinutes, targetMajorTicks);
    const int minorStep = qMax(1, majorStep / 5);
    for (int minute = 0; minute <= m_maxAlarmMinutes; minute += minorStep)
    {
        const int x = xForValue(minute);
        const bool major = minute % majorStep == 0;
        const int top = major ? ruler.top() - 22 : ruler.top() - 12;
        painter.drawLine(QPoint(x, ruler.top()), QPoint(x, top));
        if (major)
        {
            const QString text = QString::number(minute);
            painter.drawText(x - fm.horizontalAdvance(text) / 2, ruler.top() - 28, text);
        }
    }
    if (m_maxAlarmMinutes % majorStep != 0)
    {
        const int x = xForValue(m_maxAlarmMinutes);
        const QString text = QString::number(m_maxAlarmMinutes);
        painter.drawLine(QPoint(x, ruler.top()), QPoint(x, ruler.top() - 22));
        painter.drawText(x - fm.horizontalAdvance(text) / 2, ruler.top() - 28, text);
    }
    painter.drawLine(QPoint(ruler.left(), ruler.top()), QPoint(ruler.right(), ruler.top()));

    painter.setBrush(pal.color(QPalette::Base));
    painter.setPen(lineColor);
    painter.drawRect(wellRect());

    auto drawTab = [&painter, lineColor, mutedColor, highlightColor](const QRect &rect, bool valid, bool selected) {
        const QPoint top(rect.center().x(), rect.top());
        QPolygon triangle;
        triangle << top << QPoint(rect.right(), rect.bottom()) << QPoint(rect.left(), rect.bottom());
        painter.setPen(selected ? highlightColor : valid ? lineColor : mutedColor);
        painter.setBrush(selected ? highlightColor : valid ? lineColor : Qt::NoBrush);
        painter.drawPolygon(triangle);
    };

    drawTab(QRect(wellRect().center().x() - 8, wellRect().top() + 8, 16, 13), true, false);

    for (int i = 0; i < m_alarmMinutes.size(); ++i)
    {
        if (i == m_activeIndex)
        {
            continue;
        }
        drawTab(tabRect(m_alarmMinutes.at(i), ruler.top() + 5),
                true,
                hasFocus() && m_alarmMinutes.at(i) == m_selectedValue);
    }

    if (m_activeIndex >= 0 || m_draggingNewTab)
    {
        const int y = m_activeValid ? ruler.top() + 5 : qBound(0, mapFromGlobal(QCursor::pos()).y(), height() - 14);
        drawTab(tabRect(m_activeValue, y), m_activeValid, false);
    }

    if (hasFocus())
    {
        QStyleOptionFocusRect focusOption;
        focusOption.initFrom(this);
        focusOption.rect = rect().adjusted(1, 1, -1, -1);
        focusOption.backgroundColor = pal.color(QPalette::Window);
        style()->drawPrimitive(QStyle::PE_FrameFocusRect, &focusOption, &painter, this);
    }
}

void AlarmRulerWidget::keyPressEvent(QKeyEvent *event)
{
    QList<int> minutes = m_alarmMinutes;
    int index = selectedIndex();

    if (event->modifiers() == Qt::ControlModifier && (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right))
    {
        if (!minutes.isEmpty())
        {
            if (index < 0)
            {
                index = event->key() == Qt::Key_Left ? minutes.size() - 1 : 0;
            }
            else if (event->key() == Qt::Key_Left)
            {
                index = qMax(0, index - 1);
            }
            else
            {
                index = qMin(minutes.size() - 1, index + 1);
            }
            applyAlarmMinutes(minutes, minutes.at(index));
        }
        return;
    }

    if ((event->key() == Qt::Key_Insert || event->key() == Qt::Key_Plus) && minutes.size() < m_maxAlarmMinutes + 1)
    {
        int value = index >= 0 ? qMin(m_maxAlarmMinutes, minutes.at(index) + 5) : qMin(10, m_maxAlarmMinutes);
        while (minutes.contains(value) && value < m_maxAlarmMinutes)
        {
            ++value;
        }
        while (minutes.contains(value) && value > 0)
        {
            --value;
        }
        if (!minutes.contains(value))
        {
            minutes.append(value);
            applyAlarmMinutes(minutes, value);
        }
        return;
    }

    if (index < 0)
    {
        QWidget::keyPressEvent(event);
        return;
    }

    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
    {
        minutes.removeAt(index);
        const int nextSelection = minutes.isEmpty() ? -1 : minutes.at(qMin(index, minutes.size() - 1));
        applyAlarmMinutes(minutes, nextSelection);
        return;
    }

    int target = minutes.at(index);
    switch (event->key())
    {
    case Qt::Key_Left:
        target -= 1;
        break;
    case Qt::Key_Right:
        target += 1;
        break;
    case Qt::Key_PageDown:
        target -= 5;
        break;
    case Qt::Key_PageUp:
        target += 5;
        break;
    case Qt::Key_Home:
        target = 0;
        break;
    case Qt::Key_End:
        target = m_maxAlarmMinutes;
        break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }

    target = qBound(0, target, m_maxAlarmMinutes);
    if (target != minutes.at(index) && !minutes.contains(target))
    {
        minutes[index] = target;
        applyAlarmMinutes(minutes, target);
    }
}

void AlarmRulerWidget::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);

    if (event->button() != Qt::LeftButton)
    {
        QWidget::mousePressEvent(event);
        return;
    }

    m_activeIndex = tabAt(event->pos());
    m_draggingNewTab = false;
    m_pressedSelectedTab = false;
    m_dragMoved = false;
    m_pressPosition = event->pos();
    if (m_activeIndex >= 0)
    {
        m_activeValue = m_alarmMinutes.at(m_activeIndex);
        m_pressedSelectedTab = m_activeValue == m_selectedValue;
        m_selectedValue = m_activeValue;
        m_activeValid = true;
        setActivePosition(event->pos());
        return;
    }

    if (wellRect().contains(event->pos()))
    {
        m_draggingNewTab = true;
        m_activeValue = valueAt(rulerRect().right());
        m_activeValid = false;
        setActivePosition(event->pos());
        return;
    }

    QWidget::mousePressEvent(event);
}

void AlarmRulerWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_activeIndex >= 0 || m_draggingNewTab)
    {
        setActivePosition(event->pos());
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void AlarmRulerWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && (m_activeIndex >= 0 || m_draggingNewTab))
    {
        finishDrag();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void AlarmRulerWidget::setActivePosition(const QPoint &position)
{
    if ((position - m_pressPosition).manhattanLength() >= QApplication::startDragDistance())
    {
        m_dragMoved = true;
    }
    m_activeValue = valueAt(position.x());
    m_activeValid = activeBand().contains(QPoint(xForValue(m_activeValue), position.y()));
    update();
}

void AlarmRulerWidget::finishDrag()
{
    if (m_activeIndex >= 0 && m_pressedSelectedTab && !m_dragMoved)
    {
        m_activeIndex = -1;
        m_draggingNewTab = false;
        m_activeValid = false;
        m_pressedSelectedTab = false;
        m_dragMoved = false;
        applyAlarmMinutes(m_alarmMinutes, ClearAlarmSelection);
        return;
    }

    QList<int> minutes = m_alarmMinutes;
    const int removedIndex = m_activeIndex;
    const int originalValue = removedIndex >= 0 && removedIndex < minutes.size() ? minutes.at(removedIndex) : -1;
    if (m_activeIndex >= 0 && m_activeIndex < minutes.size())
    {
        minutes.removeAt(m_activeIndex);
    }

    int selectedAfterDrag = -1;
    if (m_activeValid)
    {
        if (!minutes.contains(m_activeValue))
        {
            minutes.append(m_activeValue);
            selectedAfterDrag = m_activeValue;
        }
        else if (originalValue >= 0)
        {
            minutes.append(originalValue);
            selectedAfterDrag = originalValue;
        }
    }
    else if (originalValue >= 0)
    {
        minutes.append(originalValue);
        selectedAfterDrag = originalValue;
    }

    m_activeIndex = -1;
    m_draggingNewTab = false;
    m_activeValid = false;
    m_pressedSelectedTab = false;
    m_dragMoved = false;
    const QList<int> previousMinutes = m_alarmMinutes;
    const int previousSelection = m_selectedValue;
    applyAlarmMinutes(minutes, selectedAfterDrag >= 0 ? selectedAfterDrag : ClearAlarmSelection);
    if (m_alarmMinutes == previousMinutes && m_selectedValue == previousSelection)
    {
        update();
    }
}

RecurrenceEditor::RecurrenceEditor(QWidget *parent)
    : QGroupBox(parent)
{
    Ui::RecurrenceEditor recurrenceUi;
    recurrenceUi.setupUi(this);

    m_frequencyCombo = recurrenceUi.frequencyCombo;
    m_intervalSpin = recurrenceUi.intervalSpin;
    m_unitCombo = recurrenceUi.unitCombo;
    m_weeklyDaysWidget = recurrenceUi.weeklyDaysWidget;
    m_monthlyPatternLabel = recurrenceUi.monthlyPatternLabel;
    m_monthlyPatternCombo = recurrenceUi.monthlyPatternCombo;
    m_yearlyMonthsLabel = recurrenceUi.yearlyMonthsLabel;
    m_yearlyMonthsWidget = recurrenceUi.yearlyMonthsWidget;
    m_yearlyDatesLabel = recurrenceUi.yearlyDatesLabel;
    m_yearlyDatesLine = recurrenceUi.yearlyDatesLine;
    m_yearlyDaysLabel = recurrenceUi.yearlyDaysLabel;
    m_yearlyDaysLine = recurrenceUi.yearlyDaysLine;
    m_yearlyPositionsLabel = recurrenceUi.yearlyPositionsLabel;
    m_yearlyPositionsLine = recurrenceUi.yearlyPositionsLine;
    m_weekNumbersLabel = recurrenceUi.weekNumbersLabel;
    m_weekNumbersLine = recurrenceUi.weekNumbersLine;
    m_setPositionsLabel = recurrenceUi.setPositionsLabel;
    m_setPositionsLine = recurrenceUi.setPositionsLine;
    m_endModeCombo = recurrenceUi.endModeCombo;
    m_endDateEdit = recurrenceUi.endDateEdit;
    m_countSpin = recurrenceUi.countSpin;
    m_anchorDate = QDate::currentDate();

    m_endDateEdit->setDate(QDate::currentDate().addMonths(1));

    populate();
    populateWeekdays();
    populateMonths();

    connect(this, &QGroupBox::toggled, this, [this] {
        updateState();
        Q_EMIT recurrenceEdited();
    });
    connect(m_frequencyCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        updateState();
        Q_EMIT recurrenceEdited();
    });
    connect(m_endModeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        updateState();
        Q_EMIT recurrenceEdited();
    });
    connect(m_unitCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        updateState();
        Q_EMIT recurrenceEdited();
    });
    for (QCheckBox *checkBox : std::as_const(m_weekdayChecks))
    {
        connect(checkBox, &QCheckBox::toggled, this, &RecurrenceEditor::recurrenceEdited);
    }
    for (QCheckBox *checkBox : std::as_const(m_monthChecks))
    {
        connect(checkBox, &QCheckBox::toggled, this, &RecurrenceEditor::recurrenceEdited);
    }
    connect(m_monthlyPatternCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this,
            &RecurrenceEditor::recurrenceEdited);
    connect(m_yearlyDatesLine, &QLineEdit::textEdited, this, [this] {
        updateListValidation();
        Q_EMIT recurrenceEdited();
    });
    connect(m_yearlyDaysLine, &QLineEdit::textEdited, this, [this] {
        updateListValidation();
        Q_EMIT recurrenceEdited();
    });
    connect(m_yearlyPositionsLine, &QLineEdit::textEdited, this, [this] {
        updateListValidation();
        Q_EMIT recurrenceEdited();
    });
    connect(m_weekNumbersLine, &QLineEdit::textEdited, this, [this] {
        updateListValidation();
        Q_EMIT recurrenceEdited();
    });
    connect(m_setPositionsLine, &QLineEdit::textEdited, this, [this] {
        updateListValidation();
        Q_EMIT recurrenceEdited();
    });
    connect(m_intervalSpin, qOverload<int>(&QSpinBox::valueChanged), this, &RecurrenceEditor::recurrenceEdited);
    connect(m_countSpin, qOverload<int>(&QSpinBox::valueChanged), this, &RecurrenceEditor::recurrenceEdited);
    connect(m_endDateEdit, &QDateEdit::userDateChanged, this, &RecurrenceEditor::recurrenceEdited);

    updateListValidation();
    updateState();
}

CalendarUtils::RecurrenceRule RecurrenceEditor::rule() const
{
    CalendarUtils::RecurrenceRule value;
    value.repeats = isChecked();
    const bool custom = m_frequencyCombo->currentData().toInt() == CustomFrequency;
    value.frequency =
        frequencyFromValue(custom ? m_unitCombo->currentData().toInt() : m_frequencyCombo->currentData().toInt());
    value.interval = custom ? m_intervalSpin->value() : 1;
    value.count = m_countSpin->value();
    value.endMode = static_cast<CalendarUtils::RecurrenceEndMode>(m_endModeCombo->currentData().toInt());
    value.endDate = m_endDateEdit->date();
    value.weekStart = m_weekStart;
    for (int i = 0; i < m_weekdayChecks.size(); ++i)
    {
        if (m_weekdayChecks.at(i)->isChecked())
        {
            value.weeklyDays.append(i + 1);
        }
    }
    if (value.repeats && (value.frequency == CalendarUtils::RecurrenceFrequency::Weekly ||
                          value.frequency == CalendarUtils::RecurrenceFrequency::Yearly))
    {
        value.setPositions = integerListFromText(m_setPositionsLine->text(), -366, 366);
    }
    value.monthlyPattern =
        static_cast<CalendarUtils::MonthlyRecurrencePattern>(m_monthlyPatternCombo->currentData().toInt());
    if (m_anchorDate.isValid())
    {
        value.monthlyDay = value.monthlyPattern == CalendarUtils::MonthlyRecurrencePattern::DayFromEndOfMonth
                               ? m_anchorDate.daysInMonth() - m_anchorDate.day() + 1
                               : m_anchorDate.day();
        value.monthlyOrdinal = value.monthlyPattern == CalendarUtils::MonthlyRecurrencePattern::WeekdayFromEndOfMonth
                                   ? weekdayOrdinalFromEndOfMonth(m_anchorDate)
                                   : weekdayOrdinalInMonth(m_anchorDate);
        if (value.monthlyPattern == CalendarUtils::MonthlyRecurrencePattern::WorkdayOfMonth)
        {
            value.monthlyOrdinal = workdayOrdinalInMonth(m_anchorDate);
        }
        else if (value.monthlyPattern == CalendarUtils::MonthlyRecurrencePattern::WorkdayFromEndOfMonth)
        {
            value.monthlyOrdinal = workdayOrdinalFromEndOfMonth(m_anchorDate);
        }
        value.monthlyWeekday = m_anchorDate.dayOfWeek();
    }
    if (value.repeats && value.frequency == CalendarUtils::RecurrenceFrequency::Yearly && m_anchorDate.isValid())
    {
        for (int i = 0; i < m_monthChecks.size(); ++i)
        {
            if (m_monthChecks.at(i)->isChecked())
            {
                value.yearlyMonths.append(i + 1);
            }
        }
        if (value.yearlyMonths.isEmpty())
        {
            value.yearlyMonths = QList<int>{m_anchorDate.month()};
        }
        value.yearlyDates = integerListFromText(m_yearlyDatesLine->text(), -31, 31);
        value.yearlyDays = integerListFromText(m_yearlyDaysLine->text(), -366, 366);
        value.yearlyPositions = positionListFromText(m_yearlyPositionsLine->text());
        value.weekNumbers = integerListFromText(m_weekNumbersLine->text(), -53, 53);

        if (value.yearlyDates.isEmpty() && value.yearlyDays.isEmpty() && value.yearlyPositions.isEmpty() &&
            value.weekNumbers.isEmpty())
        {
            value.yearlyDates = QList<int>{m_anchorDate.day()};
        }
    }
    if (value.repeats && value.frequency == CalendarUtils::RecurrenceFrequency::Monthly && m_loadedRule.repeats &&
        m_loadedRule.frequency == CalendarUtils::RecurrenceFrequency::Monthly &&
        value.monthlyPattern == m_loadedRule.monthlyPattern)
    {
        if (m_loadedRule.monthlyDays.size() > 1)
        {
            value.monthlyDays = m_loadedRule.monthlyDays;
        }
        if (m_loadedRule.monthlyPositions.size() > 1)
        {
            value.monthlyPositions = m_loadedRule.monthlyPositions;
        }
    }
    return value;
}

void RecurrenceEditor::setRule(const CalendarUtils::RecurrenceRule &rule)
{
    const QSignalBlocker groupBlocker(this);
    const QSignalBlocker frequencyBlocker(m_frequencyCombo);
    const QSignalBlocker intervalBlocker(m_intervalSpin);
    const QSignalBlocker unitBlocker(m_unitCombo);
    std::vector<std::unique_ptr<QSignalBlocker>> weekdayBlockers;
    weekdayBlockers.reserve(m_weekdayChecks.size());
    for (QCheckBox *checkBox : std::as_const(m_weekdayChecks))
    {
        weekdayBlockers.push_back(std::make_unique<QSignalBlocker>(checkBox));
    }
    std::vector<std::unique_ptr<QSignalBlocker>> monthBlockers;
    monthBlockers.reserve(m_monthChecks.size());
    for (QCheckBox *checkBox : std::as_const(m_monthChecks))
    {
        monthBlockers.push_back(std::make_unique<QSignalBlocker>(checkBox));
    }
    const QSignalBlocker monthlyPatternBlocker(m_monthlyPatternCombo);
    const QSignalBlocker yearlyDatesBlocker(m_yearlyDatesLine);
    const QSignalBlocker yearlyDaysBlocker(m_yearlyDaysLine);
    const QSignalBlocker yearlyPositionsBlocker(m_yearlyPositionsLine);
    const QSignalBlocker weekNumbersBlocker(m_weekNumbersLine);
    const QSignalBlocker setPositionsBlocker(m_setPositionsLine);
    const QSignalBlocker endModeBlocker(m_endModeCombo);
    const QSignalBlocker endDateBlocker(m_endDateEdit);
    const QSignalBlocker countBlocker(m_countSpin);

    m_loadedRule = rule;
    setChecked(rule.repeats);
    const int frequency = frequencyValue(rule.frequency);
    m_frequencyCombo->setCurrentIndex(rule.interval > 1 ? m_frequencyCombo->findData(CustomFrequency)
                                                        : m_frequencyCombo->findData(frequency));
    m_unitCombo->setCurrentIndex(m_unitCombo->findData(frequency));
    m_intervalSpin->setValue(qMax(1, rule.interval));
    m_countSpin->setValue(qMax(1, rule.count));
    for (int i = 0; i < m_weekdayChecks.size(); ++i)
    {
        m_weekdayChecks.at(i)->setChecked(rule.weeklyDays.contains(i + 1));
    }
    if (rule.weeklyDays.isEmpty() && m_anchorDate.isValid())
    {
        m_weekdayChecks.at(m_anchorDate.dayOfWeek() - 1)->setChecked(true);
    }
    for (int i = 0; i < m_monthChecks.size(); ++i)
    {
        m_monthChecks.at(i)->setChecked(rule.yearlyMonths.contains(i + 1));
    }
    if (rule.yearlyMonths.isEmpty() && m_anchorDate.isValid())
    {
        m_monthChecks.at(m_anchorDate.month() - 1)->setChecked(true);
    }
    m_yearlyDatesLine->setText(integerListText(rule.yearlyDates));
    m_yearlyDaysLine->setText(integerListText(rule.yearlyDays));
    m_yearlyPositionsLine->setText(positionListText(rule.yearlyPositions));
    m_weekNumbersLine->setText(integerListText(rule.weekNumbers));
    m_setPositionsLine->setText(integerListText(rule.setPositions));
    updateMonthlyPatternOptions();
    const int monthlyPatternIndex = m_monthlyPatternCombo->findData(static_cast<int>(rule.monthlyPattern));
    if (monthlyPatternIndex >= 0)
    {
        m_monthlyPatternCombo->setCurrentIndex(monthlyPatternIndex);
    }
    const int endModeIndex = m_endModeCombo->findData(static_cast<int>(rule.endMode));
    m_endModeCombo->setCurrentIndex(endModeIndex >= 0 ? endModeIndex : 0);
    m_endDateEdit->setDate(rule.endDate.isValid() ? rule.endDate : QDate::currentDate().addMonths(1));
    m_weekStart = rule.weekStart;

    updateListValidation();
    updateState();
}

void RecurrenceEditor::setAnchorDate(const QDate &date)
{
    if (!date.isValid() || date == m_anchorDate)
    {
        return;
    }

    const int previousWeekday = m_anchorDate.isValid() ? m_anchorDate.dayOfWeek() : 0;
    const int previousMonth = m_anchorDate.isValid() ? m_anchorDate.month() : 0;
    m_anchorDate = date;
    int checkedDays = 0;
    for (const QCheckBox *checkBox : std::as_const(m_weekdayChecks))
    {
        if (checkBox->isChecked())
        {
            ++checkedDays;
        }
    }

    if (checkedDays == 1 && previousWeekday >= 1 && previousWeekday <= m_weekdayChecks.size() &&
        m_weekdayChecks.at(previousWeekday - 1)->isChecked())
    {
        const QSignalBlocker previousBlocker(m_weekdayChecks.at(previousWeekday - 1));
        const QSignalBlocker currentBlocker(m_weekdayChecks.at(m_anchorDate.dayOfWeek() - 1));
        m_weekdayChecks.at(previousWeekday - 1)->setChecked(false);
        m_weekdayChecks.at(m_anchorDate.dayOfWeek() - 1)->setChecked(true);
    }

    int checkedMonths = 0;
    for (const QCheckBox *checkBox : std::as_const(m_monthChecks))
    {
        if (checkBox->isChecked())
        {
            ++checkedMonths;
        }
    }
    if (checkedMonths == 1 && previousMonth >= 1 && previousMonth <= m_monthChecks.size() &&
        m_monthChecks.at(previousMonth - 1)->isChecked())
    {
        const QSignalBlocker previousBlocker(m_monthChecks.at(previousMonth - 1));
        const QSignalBlocker currentBlocker(m_monthChecks.at(m_anchorDate.month() - 1));
        m_monthChecks.at(previousMonth - 1)->setChecked(false);
        m_monthChecks.at(m_anchorDate.month() - 1)->setChecked(true);
    }

    updateMonthlyPatternOptions();
}

void RecurrenceEditor::setDefaultEndDate(const QDate &date)
{
    if (date.isValid() && !m_endDateEdit->date().isValid())
    {
        m_endDateEdit->setDate(date.addMonths(1));
    }
}

void RecurrenceEditor::setWeekStart(int weekStart)
{
    m_weekStart = weekStart;
}

void RecurrenceEditor::populate()
{
    m_frequencyCombo->clear();
    m_frequencyCombo->addItem(tr("Daily"), frequencyValue(CalendarUtils::RecurrenceFrequency::Daily));
    m_frequencyCombo->addItem(tr("Weekly"), frequencyValue(CalendarUtils::RecurrenceFrequency::Weekly));
    m_frequencyCombo->addItem(tr("Monthly"), frequencyValue(CalendarUtils::RecurrenceFrequency::Monthly));
    m_frequencyCombo->addItem(tr("Yearly"), frequencyValue(CalendarUtils::RecurrenceFrequency::Yearly));
    m_frequencyCombo->addItem(tr("Custom"), CustomFrequency);

    m_unitCombo->clear();
    m_unitCombo->addItem(tr("day(s)"), frequencyValue(CalendarUtils::RecurrenceFrequency::Daily));
    m_unitCombo->addItem(tr("week(s)"), frequencyValue(CalendarUtils::RecurrenceFrequency::Weekly));
    m_unitCombo->addItem(tr("month(s)"), frequencyValue(CalendarUtils::RecurrenceFrequency::Monthly));
    m_unitCombo->addItem(tr("year(s)"), frequencyValue(CalendarUtils::RecurrenceFrequency::Yearly));

    m_endModeCombo->clear();
    m_endModeCombo->addItem(tr("Never"), static_cast<int>(CalendarUtils::RecurrenceEndMode::Never));
    m_endModeCombo->addItem(tr("On date"), static_cast<int>(CalendarUtils::RecurrenceEndMode::OnDate));
    m_endModeCombo->addItem(tr("After"), static_cast<int>(CalendarUtils::RecurrenceEndMode::AfterCount));
}

void RecurrenceEditor::populateWeekdays()
{
    QHBoxLayout *layout = new QHBoxLayout(m_weeklyDaysWidget);
    layout->setContentsMargins(0, 0, 0, 0);

    const QLocale locale;
    for (int weekday = 1; weekday <= 7; ++weekday)
    {
        QCheckBox *checkBox = new QCheckBox(locale.dayName(weekday, QLocale::ShortFormat), m_weeklyDaysWidget);
        m_weekdayChecks.append(checkBox);
        layout->addWidget(checkBox);
    }
    layout->addStretch(1);
}

void RecurrenceEditor::populateMonths()
{
    QGridLayout *layout = new QGridLayout(m_yearlyMonthsWidget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(2);

    const QLocale locale;
    for (int month = 1; month <= 12; ++month)
    {
        QCheckBox *checkBox = new QCheckBox(locale.monthName(month, QLocale::ShortFormat), m_yearlyMonthsWidget);
        m_monthChecks.append(checkBox);
        layout->addWidget(checkBox, (month - 1) / 6, (month - 1) % 6);
    }
}

void RecurrenceEditor::updateMonthlyPatternOptions()
{
    const QSignalBlocker blocker(m_monthlyPatternCombo);
    const int previousValue = m_monthlyPatternCombo->currentData().toInt();

    m_monthlyPatternCombo->clear();
    if (!m_anchorDate.isValid())
    {
        m_monthlyPatternCombo->addItem(tr("Day of the month"),
                                       static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::DayOfMonth));
        return;
    }

    const QLocale locale;
    const QString weekdayName = locale.dayName(m_anchorDate.dayOfWeek());
    const int dayFromEnd = m_anchorDate.daysInMonth() - m_anchorDate.day() + 1;
    const int weekdayOrdinal = weekdayOrdinalInMonth(m_anchorDate);
    const int weekdayOrdinalFromEnd = weekdayOrdinalFromEndOfMonth(m_anchorDate);

    m_monthlyPatternCombo->addItem(tr("%1 day").arg(ordinalText(m_anchorDate.day())),
                                   static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::DayOfMonth));
    m_monthlyPatternCombo->addItem(dayFromEnd == 1 ? tr("Last day") : tr("%1-last day").arg(ordinalText(dayFromEnd)),
                                   static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::DayFromEndOfMonth));

    if (isWorkday(m_anchorDate))
    {
        const int workdayOrdinal = workdayOrdinalInMonth(m_anchorDate);
        const int workdayOrdinalFromEnd = workdayOrdinalFromEndOfMonth(m_anchorDate);
        m_monthlyPatternCombo->addItem(tr("%1 working day").arg(ordinalText(workdayOrdinal)),
                                       static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::WorkdayOfMonth));
        m_monthlyPatternCombo->addItem(
            workdayOrdinalFromEnd == 1 ? tr("Last working day")
                                       : tr("%1-last working day").arg(ordinalText(workdayOrdinalFromEnd)),
            static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::WorkdayFromEndOfMonth));
    }

    m_monthlyPatternCombo->addItem(tr("%1 %2").arg(ordinalText(weekdayOrdinal), weekdayName),
                                   static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::WeekdayOfMonth));
    m_monthlyPatternCombo->addItem(weekdayOrdinalFromEnd == 1
                                       ? tr("Last %1").arg(weekdayName)
                                       : tr("%1-last %2").arg(ordinalText(weekdayOrdinalFromEnd), weekdayName),
                                   static_cast<int>(CalendarUtils::MonthlyRecurrencePattern::WeekdayFromEndOfMonth));

    const int previousIndex = m_monthlyPatternCombo->findData(previousValue);
    if (previousIndex >= 0)
    {
        m_monthlyPatternCombo->setCurrentIndex(previousIndex);
    }
}

CalendarUtils::RecurrenceFrequency RecurrenceEditor::effectiveFrequency() const
{
    const bool custom = m_frequencyCombo->currentData().toInt() == CustomFrequency;
    return frequencyFromValue(custom ? m_unitCombo->currentData().toInt() : m_frequencyCombo->currentData().toInt());
}

void RecurrenceEditor::updateListValidation()
{
    updateIntegerListValidation(
        m_yearlyDatesLine, -31, 31, tr("Comma-separated month days from -31 to 31, excluding 0."));
    updateIntegerListValidation(
        m_yearlyDaysLine, -366, 366, tr("Comma-separated year days from -366 to 366, excluding 0."));
    updatePositionListValidation(m_yearlyPositionsLine,
                                 tr("Comma-separated ordinal:weekday pairs. Weekday is 1=Monday to 7=Sunday; ordinal "
                                    "may be -53 to 53, including 0 for every matching weekday."));
    updateIntegerListValidation(
        m_weekNumbersLine, -53, 53, tr("Comma-separated ISO week numbers from -53 to 53, excluding 0."));
    updateIntegerListValidation(
        m_setPositionsLine, -366, 366, tr("Comma-separated BYSETPOS values from -366 to 366, excluding 0."));
}

void RecurrenceEditor::updateIntegerListValidation(QLineEdit *lineEdit,
                                                   int minimum,
                                                   int maximum,
                                                   const QString &baseToolTip) const
{
    const ParsedIntegerList parsed = parseIntegerList(lineEdit->text(), minimum, maximum);
    const bool invalid = !parsed.invalidTokens.isEmpty();
    lineEdit->setStyleSheet(invalid ? QStringLiteral("QLineEdit { border: 1px solid #c0392b; }") : QString());
    lineEdit->setToolTip(
        invalid ? tr("Ignored values: %1\n%2").arg(parsed.invalidTokens.join(QStringLiteral(", ")), baseToolTip)
                : baseToolTip);
}

void RecurrenceEditor::updatePositionListValidation(QLineEdit *lineEdit, const QString &baseToolTip) const
{
    const ParsedPositionList parsed = parsePositionList(lineEdit->text());
    const bool invalid = !parsed.invalidTokens.isEmpty();
    lineEdit->setStyleSheet(invalid ? QStringLiteral("QLineEdit { border: 1px solid #c0392b; }") : QString());
    lineEdit->setToolTip(
        invalid ? tr("Ignored values: %1\n%2").arg(parsed.invalidTokens.join(QStringLiteral(", ")), baseToolTip)
                : baseToolTip);
}

void RecurrenceEditor::updateState()
{
    const bool repeats = isChecked();
    const bool custom = m_frequencyCombo->currentData().toInt() == CustomFrequency;
    const CalendarUtils::RecurrenceFrequency frequency = effectiveFrequency();
    m_frequencyCombo->setEnabled(repeats);
    m_intervalSpin->setEnabled(repeats && custom);
    m_unitCombo->setEnabled(repeats && custom);
    m_weeklyDaysWidget->setVisible(repeats && frequency == CalendarUtils::RecurrenceFrequency::Weekly);
    m_monthlyPatternLabel->setVisible(repeats && frequency == CalendarUtils::RecurrenceFrequency::Monthly);
    m_monthlyPatternCombo->setVisible(repeats && frequency == CalendarUtils::RecurrenceFrequency::Monthly);
    m_monthlyPatternCombo->setEnabled(repeats && frequency == CalendarUtils::RecurrenceFrequency::Monthly);
    const bool yearly = repeats && frequency == CalendarUtils::RecurrenceFrequency::Yearly;
    const bool weeklyOrYearly = repeats && (frequency == CalendarUtils::RecurrenceFrequency::Weekly ||
                                            frequency == CalendarUtils::RecurrenceFrequency::Yearly);
    m_yearlyMonthsLabel->setVisible(yearly);
    m_yearlyMonthsWidget->setVisible(yearly);
    m_yearlyMonthsWidget->setEnabled(yearly);
    m_yearlyDatesLabel->setVisible(yearly);
    m_yearlyDatesLine->setVisible(yearly);
    m_yearlyDatesLine->setEnabled(yearly);
    m_yearlyDaysLabel->setVisible(yearly);
    m_yearlyDaysLine->setVisible(yearly);
    m_yearlyDaysLine->setEnabled(yearly);
    m_yearlyPositionsLabel->setVisible(yearly);
    m_yearlyPositionsLine->setVisible(yearly);
    m_yearlyPositionsLine->setEnabled(yearly);
    m_weekNumbersLabel->setVisible(yearly);
    m_weekNumbersLine->setVisible(yearly);
    m_weekNumbersLine->setEnabled(yearly);
    m_setPositionsLabel->setVisible(weeklyOrYearly);
    m_setPositionsLine->setVisible(weeklyOrYearly);
    m_setPositionsLine->setEnabled(weeklyOrYearly);
    m_endModeCombo->setEnabled(repeats);
    m_endDateEdit->setEnabled(repeats && m_endModeCombo->currentData().toInt() ==
                                             static_cast<int>(CalendarUtils::RecurrenceEndMode::OnDate));
    m_countSpin->setEnabled(repeats && m_endModeCombo->currentData().toInt() ==
                                           static_cast<int>(CalendarUtils::RecurrenceEndMode::AfterCount));
}
