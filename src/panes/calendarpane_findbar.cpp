#include "calendarpane.h"
#include "ui_calendarpane.h"

#include "eventreader.h"
#include "daytimelinewidget.h"

#include <QIcon>
#include <QLineEdit>
#include <QShortcut>
#include <QToolButton>

#include <optional>

void CalendarPane::showFindBar()
{
    m_findVisible = true;
    ui->widgetEventFindBar->setVisible(m_eventsPaneVisible);
    ui->lineEditEventFind->setFocus(Qt::ShortcutFocusReason);
    ui->lineEditEventFind->selectAll();
}

void CalendarPane::hideFindBar()
{
    m_findVisible = false;
    ui->labelEventFindStatus->clear();
    ui->widgetEventFindBar->hide();
}

bool CalendarPane::findEvent(bool forward)
{
    if (!m_findVisible)
    {
        showFindBar();
    }
    const QString needle = ui->lineEditEventFind->text();
    if (needle.isEmpty())
    {
        ui->lineEditEventFind->setFocus(Qt::ShortcutFocusReason);
        return false;
    }
    if (!m_deps.eventReader)
    {
        return false;
    }

    const EventOccurrence currentSelected = ui->dayTimeline->selectedEvent();
    const QDate startDate = m_selectedDate.isValid() ? m_selectedDate : QDate::currentDate();
    const std::optional<EventOccurrence> match = m_deps.eventReader->searchOccurrences(
        needle,
        startDate,
        forward ? EventReader::SearchDirection::Forward : EventReader::SearchDirection::Backward,
        currentSelected,
        [this](const QString &collectionId) { return isCalendarCollectionVisible(collectionId); });
    if (!match)
    {
        ui->labelEventFindStatus->setText(tr("No more items"));
        return false;
    }

    const EventOccurrence event = *match;
    const QDate hitDate = event.start.date();
    if (hitDate != startDate)
    {
        setSelectedDate(hitDate);
        reloadCalendar();
    }
    ui->dayTimeline->selectEvent(event);
    ui->labelEventFindStatus->clear();
    return true;
}

void CalendarPane::setupFindBar()
{
    ui->widgetEventFindBar->hide();
    ui->toolButtonCloseEventFind->setIcon(QIcon::fromTheme(QStringLiteral("window-close")));
    ui->lineEditEventFind->setPlaceholderText(tr("Find"));
    ui->lineEditEventFind->addAction(QIcon::fromTheme(QStringLiteral("edit-find")), QLineEdit::LeadingPosition);
    ui->lineEditQuickTask->addAction(QIcon::fromTheme(QStringLiteral("list-add")), QLineEdit::LeadingPosition);
    connect(ui->toolButtonCloseEventFind, &QToolButton::clicked, this, &CalendarPane::hideFindBar);
    QShortcut *closeEventFindShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), ui->widgetEventFindBar);
    closeEventFindShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(closeEventFindShortcut, &QShortcut::activated, this, &CalendarPane::hideFindBar);
    connect(ui->toolButtonEventFindNext, &QToolButton::clicked, this, [this]() { findEvent(true); });
    connect(ui->toolButtonEventFindPrev, &QToolButton::clicked, this, [this]() { findEvent(false); });
    connect(ui->lineEditEventFind, &QLineEdit::returnPressed, this, [this]() { findEvent(true); });
    connect(ui->lineEditEventFind, &QLineEdit::textChanged, this, [this]() {
        ui->labelEventFindStatus->clear();
    });
}
