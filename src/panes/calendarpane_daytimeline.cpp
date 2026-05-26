#include "calendarpane.h"
#include "ui_calendarpane.h"

#include "eventoccurrences.h"
#include "daytimelinewidget.h"

#include <QDesktopServices>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>
#include <QUrl>

namespace {
QString eventAttachmentUri(const EventOccurrence &event)
{
    return CalendarSnapshot::eventDisplaySnapshot(event).attachmentUri;
}
QUrl occurrenceUrl(const EventOccurrence &event)
{
    return CalendarSnapshot::eventDisplaySnapshot(event).url;
}
QUrl openableUrlFromText(const QString &text, bool preferLocalFile)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
    {
        return {};
    }
    const QUrl url(trimmed);
    if (url.isValid() && !url.scheme().isEmpty())
    {
        return url;
    }
    return preferLocalFile ? QUrl::fromLocalFile(trimmed) : QUrl::fromUserInput(trimmed);
}
} // namespace

void CalendarPane::setupTimeline()
{
    connect(ui->dayTimeline,
            &DayTimelineWidget::eventActivated,
            this,
            [this](const EventOccurrence &event) { updateEvent(event); });
    connect(ui->dayTimeline, &DayTimelineWidget::eventSelected, this, [this](const EventOccurrence &) {
        ui->listViewDay->clearSelection();
        Q_EMIT selectionChanged();
        Q_EMIT capabilitiesChanged();
    });
    connect(ui->dayTimeline,
            &DayTimelineWidget::eventTimeChangeRequested,
            this,
            [this](const EventOccurrence &event, const QTime &startTime, const QTime &endTime) {
                rescheduleEvent(event, startTime, endTime);
            });
    connect(ui->dayTimeline,
            &DayTimelineWidget::eventCreationRequested,
            this,
            [this](const QTime &startTime, const QTime &endTime) { newEvent(startTime, endTime); });
    connect(ui->dayTimeline,
            &DayTimelineWidget::contextMenuRequested,
            this,
            [this](const EventOccurrence &occurrence,
                   const QTime &startTime,
                   const QTime &endTime,
                   const QPoint &globalPos) {
                QMenu menu(this);
                QAction *newAction =
                    menu.addAction(QIcon::fromTheme(QStringLiteral("view-calendar-day")), tr("New Event"));
                menu.addSeparator();
                QAction *editAction = menu.addAction(tr("Edit Event"));
                const bool eventCompleted = CalendarSnapshot::eventDisplaySnapshot(occurrence).completed;
                QAction *completedAction =
                    menu.addAction(eventCompleted ? tr("Mark as Not Done") : tr("Mark as Done"));
                menu.addSeparator();
                QAction *openUrlAction = menu.addAction(tr("Open URL"));
                QAction *openAttachmentAction =
                    menu.addAction(QIcon::fromTheme(QStringLiteral("mail-attachment")), tr("Open Attachment"));
                menu.addSeparator();
                QAction *deleteAction =
                    menu.addAction(QIcon::fromTheme(QStringLiteral("edit-delete")), tr("Delete Event"));
                const bool hasEvent = !occurrence.ref.storage.href.isEmpty();
                const QUrl eventUrl =
                    hasEvent ? openableUrlFromText(occurrenceUrl(occurrence).toString(), false) : QUrl();
                const QUrl attachmentUrl =
                    hasEvent ? openableUrlFromText(eventAttachmentUri(occurrence), true) : QUrl();
                const bool canChange = canChangeEvent(occurrence);
                editAction->setEnabled(hasEvent);
                completedAction->setEnabled(canChange);
                openUrlAction->setEnabled(eventUrl.isValid() && !eventUrl.isEmpty());
                openAttachmentAction->setEnabled(attachmentUrl.isValid() && !attachmentUrl.isEmpty());
                deleteAction->setEnabled(hasEvent);

                QAction *selectedAction = menu.exec(globalPos);
                if (selectedAction == newAction)
                {
                    newEvent(startTime, endTime);
                }
                else if (selectedAction == editAction && hasEvent)
                {
                    updateEvent(occurrence);
                }
                else if (selectedAction == completedAction && canChange)
                {
                    setEventCompleted(occurrence, !eventCompleted);
                }
                else if (selectedAction == openUrlAction && openUrlAction->isEnabled())
                {
                    if (!QDesktopServices::openUrl(eventUrl))
                    {
                        QMessageBox::warning(this, tr("Organizer"), tr("Could not open the event URL."));
                    }
                }
                else if (selectedAction == openAttachmentAction && openAttachmentAction->isEnabled())
                {
                    if (!QDesktopServices::openUrl(attachmentUrl))
                    {
                        QMessageBox::warning(this, tr("Organizer"), tr("Could not open the event attachment."));
                    }
                }
                else if (selectedAction == deleteAction && hasEvent)
                {
                    deleteEventWithPrompt(occurrence);
                }
            });

    connect(ui->lineEditQuickTask, &QLineEdit::returnPressed, this, [this]() {
        const QString title = ui->lineEditQuickTask->text().trimmed();
        if (title.isEmpty())
        {
            return;
        }
        quickAddTask(title);
        ui->lineEditQuickTask->clear();
    });
}
