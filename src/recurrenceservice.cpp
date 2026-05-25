#include "recurrenceservice.h"

#include "calendarsnapshot_p.h"
#include "eventpatcher.h"

#include <QTimeZone>

#include <KCalendarCore/Calendar>
#include <KCalendarCore/Recurrence>

#include <utility>

namespace {

QString attachmentUri(const KCalendarCore::Event::Ptr &event)
{
    if (event.isNull())
    {
        return {};
    }
    const KCalendarCore::Attachment::List attachments = event->attachments();
    for (const KCalendarCore::Attachment &attachment : attachments)
    {
        if (attachment.isUri())
        {
            return attachment.uri();
        }
    }
    return {};
}

KCalendarCore::Event::Ptr createSingleOccurrenceException(const KCalendarCore::Event::Ptr &master,
                                                          const QDateTime &recurrenceId)
{
    // The third createException argument is thisAndFuture; false creates one
    // detached occurrence instead of rebasing the remainder of the series.
    const KCalendarCore::Incidence::Ptr exceptionIncidence =
        KCalendarCore::Calendar::createException(master.dynamicCast<KCalendarCore::Incidence>(), recurrenceId, false);
    return exceptionIncidence.dynamicCast<KCalendarCore::Event>();
}

} // namespace

QDateTime RecurrenceService::recurrenceIdForOccurrence(const AppointmentOccurrence &occurrence)
{
    if (occurrence.ref.recurrenceId.isValid())
    {
        return occurrence.ref.recurrenceId;
    }
    const AppointmentDisplaySnapshot display = CalendarSnapshot::appointmentDisplaySnapshot(occurrence);
    if (display.hasRecurrenceId)
    {
        return display.eventRecurrenceId;
    }
    return {};
}

KCalendarCore::Event::Ptr RecurrenceService::masterEventForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                               const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return {};
    }
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (!event.isNull() && event->uid() == uid && !event->hasRecurrenceId())
        {
            return event;
        }
    }
    return {};
}

KCalendarCore::Event::Ptr RecurrenceService::exceptionEventForRecurrenceId(
    const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid, const QDateTime &recurrenceId)
{
    if (calendar.isNull() || uid.isEmpty() || !recurrenceId.isValid())
    {
        return {};
    }
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (!event.isNull() && event->uid() == uid && event->hasRecurrenceId() &&
            RecurrenceUtils::sameRecurrenceId(event->recurrenceId(), recurrenceId))
        {
            return event;
        }
    }
    return {};
}

void RecurrenceService::removeExceptionEventForRecurrenceId(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                            const QString &uid,
                                                            const QDateTime &recurrenceId)
{
    const KCalendarCore::Event::Ptr event = exceptionEventForRecurrenceId(calendar, uid, recurrenceId);
    if (!event.isNull())
    {
        calendar->deleteEvent(event);
    }
}

void RecurrenceService::removeExceptionEventsForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                    const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return;
    }
    const KCalendarCore::Event::List events = calendar->events();
    for (const KCalendarCore::Event::Ptr &event : events)
    {
        if (!event.isNull() && event->uid() == uid && event->hasRecurrenceId())
        {
            calendar->deleteEvent(event);
        }
    }
}

bool RecurrenceService::hasExceptionStateForUid(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                const QString &uid,
                                                const KCalendarCore::Event::Ptr &master)
{
    if (calendar.isNull() || uid.isEmpty() || master.isNull())
    {
        return false;
    }
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (!event.isNull() && event->uid() == uid && event->hasRecurrenceId())
        {
            return true;
        }
    }
    const KCalendarCore::Recurrence *recurrence = master->recurrence();
    return recurrence && (!recurrence->exDates().isEmpty() || !recurrence->exDateTimes().isEmpty());
}

RecurrenceService::CalendarResult RecurrenceService::updateSeries(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                                  const QString &uid,
                                                                  const AppointmentOccurrence &currentOccurrence,
                                                                  const EventFields &patch)
{
    CalendarResult result;
    result.calendar = CalendarSnapshot::cloneCalendar(calendar);
    if (result.calendar.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    result.status = updateSeriesInPlace(result.calendar, uid, currentOccurrence, patch);
    return result;
}

StorageResult<CalendarObject> RecurrenceService::updateSeries(CalendarObject object,
                                                              const AppointmentOccurrence &currentOccurrence,
                                                              const EventFields &patch)
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;
    const CalendarResult calendarResult =
        updateSeries(CalendarSnapshot::calendarForObject(object), object.uid, currentOccurrence, patch);
    result.status = calendarResult.status;
    if (calendarResult.isOk())
    {
        result.snapshot = CalendarSnapshot::calendarObjectSnapshot(
            object.storage, object.uid, calendarResult.calendar, CalendarSnapshot::PayloadShape::Calendar);
    }
    return result;
}

StorageStatus RecurrenceService::updateSeriesInPlace(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                     const QString &uid,
                                                     const AppointmentOccurrence &currentOccurrence,
                                                     const EventFields &patch)
{
    if (calendar.isNull() || uid.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(currentOccurrence))
    {
        return StorageStatus::Unsupported;
    }

    const KCalendarCore::Event::Ptr master = masterEventForUid(calendar, uid);
    if (master.isNull())
    {
        return StorageStatus::NotFound;
    }

    const bool protectedExceptionState = hasExceptionStateForUid(calendar, uid, master);
    const QDateTime originalStart = master->dtStart();
    const QDateTime originalEnd = master->dtEnd();
    const CalendarUtils::RecurrenceRule originalRecurrenceRule = CalendarUtils::recurrenceRule(
        master.dynamicCast<KCalendarCore::Incidence>(), patch.recurrenceRule.endDate, patch.recurrenceRule.weekStart);
    const QString originalAttachmentUri = attachmentUri(master);
    const QList<int> originalAlarmMinutes = CalendarUtils::alarmMinutes(master);
    if (protectedExceptionState && originalRecurrenceRule != patch.recurrenceRule)
    {
        return StorageStatus::Conflict;
    }

    const bool applyAttachment = patch.attachmentUri != originalAttachmentUri;
    const bool applyAlarms = patch.alarmMinutes != originalAlarmMinutes;
    const bool applyDateTime = dateTimeFieldsChanged(patch, originalStart, originalEnd, master->allDay());
    const bool applyRecurrence = !protectedExceptionState;
    EventPatcher::Options options;
    options.recurrence = applyRecurrence;
    options.attachment = applyAttachment;
    options.alarms = applyAlarms;
    options.dateTime = applyDateTime;
    options.timeZone = false;
    options.summary = patch.title != master->summary();
    options.location = patch.location != master->location();
    options.description = patch.description != master->description();
    options.url = QUrl(patch.url.trimmed()) != master->url();
    options.priority = patch.priority != master->priority();
    options.highlightMode =
        patch.highlightMode != CalendarUtils::highlightMode(master.dynamicCast<KCalendarCore::Incidence>());
    options.earlyWarningDays =
        patch.earlyWarningDays != CalendarUtils::earlyWarningDays(master.dynamicCast<KCalendarCore::Incidence>());
    options.completed = patch.completed != CalendarUtils::isEventCompleted(master);

    KCalendarCore::Event::Ptr editedMaster(master->clone());
    if (editedMaster.isNull())
    {
        return StorageStatus::IoError;
    }
    applyPatchToEvent(editedMaster, patch, options);
    editedMaster->setUid(uid);
    if (protectedExceptionState && (editedMaster->dtStart() != originalStart || editedMaster->dtEnd() != originalEnd))
    {
        return StorageStatus::Conflict;
    }

    applyPatchToEvent(master, patch, options);
    master->setUid(uid);
    if (!editedMaster->recurs())
    {
        removeExceptionEventsForUid(calendar, uid);
    }

    return StorageStatus::Ok;
}

RecurrenceService::CalendarResult
RecurrenceService::updateOccurrence(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                    const QString &uid,
                                    const AppointmentOccurrence &currentOccurrence,
                                    const EventFields &patch)
{
    CalendarResult result;
    result.calendar = CalendarSnapshot::cloneCalendar(calendar);
    if (result.calendar.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    result.status = updateOccurrenceInPlace(result.calendar, uid, currentOccurrence, patch);
    return result;
}

StorageResult<CalendarObject> RecurrenceService::updateOccurrence(CalendarObject object,
                                                                  const AppointmentOccurrence &currentOccurrence,
                                                                  const EventFields &patch)
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;
    const CalendarResult calendarResult =
        updateOccurrence(CalendarSnapshot::calendarForObject(object), object.uid, currentOccurrence, patch);
    result.status = calendarResult.status;
    if (calendarResult.isOk())
    {
        result.snapshot = CalendarSnapshot::calendarObjectSnapshot(
            object.storage, object.uid, calendarResult.calendar, CalendarSnapshot::PayloadShape::Calendar);
    }
    return result;
}

StorageStatus RecurrenceService::updateOccurrenceInPlace(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                         const QString &uid,
                                                         const AppointmentOccurrence &currentOccurrence,
                                                         const EventFields &patch)
{
    if (calendar.isNull() || uid.isEmpty() || !CalendarSnapshot::hasAppointmentSnapshot(currentOccurrence))
    {
        return StorageStatus::Unsupported;
    }

    const QDateTime recurrenceId = recurrenceIdForOccurrence(currentOccurrence);
    if (!recurrenceId.isValid())
    {
        return StorageStatus::Unsupported;
    }
    const KCalendarCore::Event::Ptr master = masterEventForUid(calendar, uid);
    if (master.isNull())
    {
        return StorageStatus::NotFound;
    }
    if (!master->recurs())
    {
        return StorageStatus::Unsupported;
    }

    KCalendarCore::Event::Ptr exception = exceptionEventForRecurrenceId(calendar, uid, recurrenceId);
    const bool existingException = !exception.isNull();
    if (!existingException)
    {
        // KF6's createException clones recurrence-owned incidence state and
        // anchors it to recurrenceId. Keep recurrenceId/THISANDFUTURE writes
        // below explicit so future KF6 behavior changes stay localized here.
        exception = createSingleOccurrenceException(master, recurrenceId);
    }
    if (exception.isNull())
    {
        return StorageStatus::IoError;
    }

    QString originalAttachmentUri;
    QList<int> originalAlarmMinutes;
    if (existingException)
    {
        originalAttachmentUri = attachmentUri(exception);
        originalAlarmMinutes = CalendarUtils::alarmMinutes(exception);
    }

    EventFields occurrencePatch = patch;
    occurrencePatch.recurrenceRule.repeats = false;
    if (!occurrencePatch.allDay)
    {
        const QDateTime normalizedStart = RecurrenceUtils::eventDateTimeFromDisplay(
            occurrencePatch.date, occurrencePatch.startTime, currentOccurrence.start, exception->dtStart());
        const QDateTime normalizedEnd = RecurrenceUtils::eventDateTimeFromDisplay(
            occurrencePatch.date,
            occurrencePatch.endTime,
            currentOccurrence.end,
            exception->dtEnd().isValid() ? exception->dtEnd() : exception->dtStart());
        occurrencePatch.date = normalizedStart.date();
        occurrencePatch.startTime = normalizedStart.time();
        occurrencePatch.endTime = normalizedEnd.time();
    }
    const bool applyAttachment = !existingException || occurrencePatch.attachmentUri != originalAttachmentUri;
    const bool applyAlarms = !existingException || occurrencePatch.alarmMinutes != originalAlarmMinutes;
    const bool applyDateTime =
        dateTimeFieldsChanged(patch,
                              currentOccurrence.start,
                              currentOccurrence.end,
                              CalendarSnapshot::appointmentDisplaySnapshot(currentOccurrence).allDay);
    EventPatcher::Options options;
    options.recurrence = false;
    options.attachment = applyAttachment;
    options.alarms = applyAlarms;
    options.dateTime = applyDateTime;
    options.timeZone = false;
    options.summary = !existingException || occurrencePatch.title != exception->summary();
    options.location = !existingException || occurrencePatch.location != exception->location();
    options.description = !existingException || occurrencePatch.description != exception->description();
    options.url = !existingException || QUrl(occurrencePatch.url.trimmed()) != exception->url();
    options.priority = !existingException || occurrencePatch.priority != exception->priority();
    options.highlightMode =
        !existingException || occurrencePatch.highlightMode !=
                                  CalendarUtils::highlightMode(exception.dynamicCast<KCalendarCore::Incidence>());
    options.earlyWarningDays =
        !existingException || occurrencePatch.earlyWarningDays !=
                                  CalendarUtils::earlyWarningDays(exception.dynamicCast<KCalendarCore::Incidence>());
    options.completed = !existingException || occurrencePatch.completed != CalendarUtils::isEventCompleted(exception);
    applyPatchToEvent(exception, occurrencePatch, options);
    exception->setUid(uid);
    exception->setRecurrenceId(recurrenceId);
    if (!existingException)
    {
        exception->setThisAndFuture(false);
    }

    if (!existingException && !calendar->addEvent(exception))
    {
        return StorageStatus::IoError;
    }
    return StorageStatus::Ok;
}

RecurrenceService::CalendarResult RecurrenceService::deleteOccurrence(
    const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid, const OccurrenceRef &occurrence)
{
    CalendarResult result;
    result.calendar = CalendarSnapshot::cloneCalendar(calendar);
    if (result.calendar.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    result.status = deleteOccurrenceInPlace(result.calendar, uid, occurrence);
    return result;
}

StorageResult<CalendarObject> RecurrenceService::deleteOccurrence(CalendarObject object,
                                                                  const OccurrenceRef &occurrence)
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;
    const CalendarResult calendarResult =
        deleteOccurrence(CalendarSnapshot::calendarForObject(object), object.uid, occurrence);
    result.status = calendarResult.status;
    if (calendarResult.isOk())
    {
        result.snapshot = CalendarSnapshot::calendarObjectSnapshot(
            object.storage, object.uid, calendarResult.calendar, CalendarSnapshot::PayloadShape::Calendar);
    }
    return result;
}

StorageStatus RecurrenceService::deleteOccurrenceInPlace(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                         const QString &uid,
                                                         const OccurrenceRef &occurrence)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return StorageStatus::Unsupported;
    }

    const QDateTime recurrenceId = occurrence.recurrenceId;
    if (!recurrenceId.isValid())
    {
        return StorageStatus::Unsupported;
    }
    const KCalendarCore::Event::Ptr master = masterEventForUid(calendar, uid);
    if (master.isNull())
    {
        return StorageStatus::NotFound;
    }
    if (!master->recurs())
    {
        return StorageStatus::Unsupported;
    }

    const KCalendarCore::Event::Ptr exception = exceptionEventForRecurrenceId(calendar, uid, recurrenceId);
    if (!exception.isNull() && exception->thisAndFuture())
    {
        if (!moveThisAndFutureExceptionPastDeletedAnchor(calendar, master, exception, recurrenceId))
        {
            return StorageStatus::IoError;
        }
    }
    else
    {
        removeExceptionEventForRecurrenceId(calendar, uid, recurrenceId);
    }
    if (master->allDay())
    {
        master->recurrence()->addExDate(recurrenceId.date());
    }
    else
    {
        master->recurrence()->addExDateTime(recurrenceId);
    }

    return StorageStatus::Ok;
}

bool RecurrenceService::moveThisAndFutureExceptionPastDeletedAnchor(const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                                                    const KCalendarCore::Event::Ptr &master,
                                                                    const KCalendarCore::Event::Ptr &exception,
                                                                    const QDateTime &recurrenceId)
{
    if (calendar.isNull() || master.isNull() || exception.isNull() || !exception->thisAndFuture())
    {
        return false;
    }
    KCalendarCore::Recurrence *recurrence = master->recurrence();
    if (!recurrence)
    {
        return false;
    }

    const QDateTime nextRecurrenceId = recurrence->getNextDateTime(recurrenceId);
    if (!nextRecurrenceId.isValid())
    {
        return calendar->deleteEvent(exception);
    }
    const KCalendarCore::Event::Ptr existingDestination =
        exceptionEventForRecurrenceId(calendar, exception->uid(), nextRecurrenceId);
    if (!existingDestination.isNull() && existingDestination != exception)
    {
        return false;
    }

    KCalendarCore::Event::Ptr movedException(exception->clone());
    if (movedException.isNull())
    {
        return false;
    }
    movedException->setRecurrenceId(nextRecurrenceId);
    movedException->setThisAndFuture(true);
    movedException->setDtStart(RecurrenceUtils::shiftedByRecurrenceIdDelta(
        exception->dtStart(), recurrenceId, nextRecurrenceId, exception->allDay()));
    if (exception->dtEnd().isValid())
    {
        movedException->setDtEnd(RecurrenceUtils::shiftedByRecurrenceIdDelta(
            exception->dtEnd(), recurrenceId, nextRecurrenceId, exception->allDay()));
    }

    if (!calendar->deleteEvent(exception))
    {
        return false;
    }
    if (calendar->addEvent(movedException))
    {
        return true;
    }
    calendar->addEvent(exception);
    return false;
}

bool RecurrenceUtils::sameRecurrenceId(const QDateTime &left, const QDateTime &right)
{
    if (!left.isValid() || !right.isValid())
    {
        return false;
    }
    if (left == right)
    {
        return true;
    }
    if (left.date() == right.date() && left.time() == right.time() && left.timeSpec() == Qt::LocalTime &&
        right.timeSpec() == Qt::LocalTime)
    {
        return true;
    }
    if (left.timeSpec() != Qt::LocalTime && right.timeSpec() != Qt::LocalTime)
    {
        return left.toUTC() == right.toUTC();
    }
    return false;
}

QDateTime RecurrenceUtils::shiftedByRecurrenceIdDelta(const QDateTime &dateTime,
                                                      const QDateTime &fromRecurrenceId,
                                                      const QDateTime &toRecurrenceId,
                                                      bool allDay)
{
    if (!dateTime.isValid() || !fromRecurrenceId.isValid() || !toRecurrenceId.isValid())
    {
        return dateTime;
    }
    if (allDay)
    {
        return dateTime.addDays(fromRecurrenceId.date().daysTo(toRecurrenceId.date()));
    }
    return dateTime.addDays(fromRecurrenceId.date().daysTo(toRecurrenceId.date()))
        .addSecs(fromRecurrenceId.time().secsTo(toRecurrenceId.time()));
}

void RecurrenceService::applyPatchToEvent(const KCalendarCore::Event::Ptr &event,
                                          const EventFields &patch,
                                          EventPatcher::Options options)
{
    EventPatcher::applyToEvent(event, patch, options);
}

bool RecurrenceService::dateTimeFieldsChanged(const EventFields &patch,
                                              const QDateTime &start,
                                              const QDateTime &end,
                                              bool allDay)
{
    return EventPatcher::dateTimeFieldsChanged(patch, start, end, allDay);
}

QDateTime RecurrenceUtils::eventDateTimeFromDisplay(const QDate &date,
                                                    const QTime &time,
                                                    const QDateTime &displayReference,
                                                    const QDateTime &eventReference)
{
    if (!date.isValid() || !time.isValid() || !eventReference.isValid())
    {
        return QDateTime(date, time);
    }

    QDateTime displayDateTime;
    if (displayReference.timeSpec() == Qt::TimeZone && displayReference.timeZone().isValid())
    {
        displayDateTime = QDateTime(date, time, displayReference.timeZone());
    }
    else if (displayReference.timeSpec() == Qt::UTC)
    {
        displayDateTime = QDateTime(date, time, QTimeZone::UTC);
    }
    else if (displayReference.timeSpec() == Qt::OffsetFromUTC)
    {
        displayDateTime = QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(displayReference.offsetFromUtc()));
    }
    else
    {
        displayDateTime = QDateTime(date, time);
    }

    if (eventReference.timeSpec() == Qt::TimeZone && eventReference.timeZone().isValid())
    {
        return displayDateTime.toTimeZone(eventReference.timeZone());
    }
    if (eventReference.timeSpec() == Qt::UTC)
    {
        return displayDateTime.toUTC();
    }
    if (eventReference.timeSpec() == Qt::OffsetFromUTC)
    {
        return QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(eventReference.offsetFromUtc()));
    }
    return QDateTime(date, time);
}
