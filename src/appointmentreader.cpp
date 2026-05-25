#include "appointmentreader.h"

#include "appointmentoccurrences.h"
#include "calendareditormapper.h"
#include "calendarobjectrepository.h"
#include "calendarobjectutils.h"
#include "recurrenceservice.h"
#include "vdirioscheduler.h"
#include "vdiritemrepository.h"

#include <QDebug>
#include <QMutexLocker>

#include <KCalendarCore/Todo>

namespace {

bool calendarContainsUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &uid)
{
    if (calendar.isNull() || uid.isEmpty())
    {
        return false;
    }
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (!event.isNull() && event->uid() == uid)
        {
            return true;
        }
    }
    for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
    {
        if (!todo.isNull() && todo->uid() == uid)
        {
            return true;
        }
    }
    return false;
}

ReadFailure readFailureForCalendarItem(const QString &collectionId,
                                       const CalendarObjectRepository::ReadResult &readResult)
{
    StorageRef storage = readResult.object.storage;
    if (storage.collectionId.isEmpty())
    {
        storage.collectionId = collectionId;
    }
    return ReadFailure{storage, readResult.status};
}

} // namespace

AppointmentReader::AppointmentReader(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_collections(collections)
    , m_vdirIo(vdirIo)
{}

EventFields AppointmentReader::defaultAppointmentEditorData(const QDate &date, const QLocale &locale) const
{
    return CalendarEditorMapper::defaultAppointment(date, locale);
}

EventFields AppointmentReader::editorDataForOccurrence(const AppointmentOccurrence &appointment,
                                                       const QLocale &locale) const
{
    return CalendarEditorMapper::fromAppointmentOccurrence(appointment, locale);
}

QList<AppointmentOccurrence> AppointmentReader::occurrencesForObject(const CalendarObject &object,
                                                                     const QDate &rangeStart,
                                                                     const QDate &rangeEnd) const
{
    const OccurrenceCacheKey cacheKey{itemKeyForStorage(object.storage), object.uid, rangeStart, rangeEnd};
    {
        QMutexLocker locker(&m_occurrenceCacheMutex);
        const auto cached = m_occurrenceCache.constFind(cacheKey);
        if (cached != m_occurrenceCache.constEnd())
        {
            m_occurrenceCacheLru.removeAll(cacheKey);
            m_occurrenceCacheLru.append(cacheKey);
            return cached.value();
        }
    }

    const QList<AppointmentOccurrence> occurrences = AppointmentOccurrences::occurrenceSnapshots(
        CalendarSnapshot::calendarForObject(object), object.storage, object.uid, rangeStart, rangeEnd);
    {
        QMutexLocker locker(&m_occurrenceCacheMutex);
        while (m_occurrenceCache.size() >= 512 && !m_occurrenceCacheLru.isEmpty())
        {
            m_occurrenceCache.remove(m_occurrenceCacheLru.takeFirst());
        }
        m_occurrenceCache.insert(cacheKey, occurrences);
        m_occurrenceCacheLru.removeAll(cacheKey);
        m_occurrenceCacheLru.append(cacheKey);
    }
    return occurrences;
}

void AppointmentReader::clearCache() const
{
    QMutexLocker locker(&m_occurrenceCacheMutex);
    m_occurrenceCache.clear();
    m_occurrenceCacheLru.clear();
}

void AppointmentReader::clearCacheForCollections(const QSet<QString> &collectionIds) const
{
    if (collectionIds.isEmpty())
    {
        return;
    }

    QMutexLocker locker(&m_occurrenceCacheMutex);
    for (auto it = m_occurrenceCache.begin(); it != m_occurrenceCache.end();)
    {
        if (collectionIds.contains(it.key().item.collectionId))
        {
            m_occurrenceCacheLru.removeAll(it.key());
            it = m_occurrenceCache.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

QList<CalendarObject> AppointmentReader::calendarObjectSummaries(QList<ReadFailure> *readFailures) const
{
    QList<CalendarObject> items;
    for (const Collection &collection : m_collections.calendarList())
    {
        const CalendarObjectRepository repository(collection, m_vdirIo);
        if (!repository.isValid())
        {
            continue;
        }
        for (const CalendarObjectRepository::ReadResult &readResult : repository.readObjects())
        {
            if (!readResult.isOk())
            {
                qWarning() << "Skipping calendar item" << collection.id << readResult.object.storage.href
                           << storageStatusName(readResult.status);
                if (readFailures)
                {
                    readFailures->append(readFailureForCalendarItem(collection.id, readResult));
                }
                continue;
            }
            items.append(readResult.object);
        }
    }
    return items;
}

AppointmentOccurrence AppointmentReader::appointmentSeriesSnapshot(const OccurrenceRef &occurrence) const
{
    if (!occurrence.storage.isValid())
    {
        return {};
    }

    const std::optional<Collection> collection = m_collections.calendarForRead(occurrence.storage.collectionId);
    if (!collection)
    {
        return {};
    }

    const CalendarObjectRepository repository(*collection, m_vdirIo);
    if (!repository.isValid())
    {
        return {};
    }
    const CalendarObjectRepository::ReadResult readResult =
        repository.readCurrentObject(occurrence.storage.href, occurrence.storage.etag);
    if (!readResult.isOk())
    {
        return {};
    }

    const CalendarObject storedObject = readResult.object;
    const KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(storedObject);
    if (!CalendarObjectUtils::isSupportedCalendar(calendar))
    {
        return {};
    }

    const QString uid = !occurrence.uid.isEmpty() && calendarContainsUid(calendar, occurrence.uid)
                            ? occurrence.uid
                            : CalendarObjectUtils::calendarUid(calendar, occurrence.uid);
    const KCalendarCore::Event::Ptr master = RecurrenceService::masterEventForUid(calendar, uid);
    if (uid.isEmpty() || master.isNull())
    {
        return {};
    }

    AppointmentOccurrence series;
    series.ref.storage = storedObject.storage;
    series.ref.uid = uid;
    series.start = master->dtStart();
    series.end = master->dtEnd().isValid() ? master->dtEnd() : master->dtStart();
    series.display = CalendarSnapshot::appointmentDisplaySnapshotFromEvent(master, {}, series.start, series.end);
    return series;
}

QList<AppointmentOccurrence> AppointmentReader::appointmentOccurrencesInDateRange(
    const QDate &rangeStart, const QDate &rangeEnd, QList<ReadFailure> *readFailures) const
{
    QList<AppointmentOccurrence> appointmentList;
    if (!rangeStart.isValid() || !rangeEnd.isValid() || rangeEnd < rangeStart)
    {
        return appointmentList;
    }

    for (const Collection &collection : m_collections.calendarList())
    {
        const CalendarObjectRepository repository(collection, m_vdirIo);
        if (!repository.isValid())
        {
            continue;
        }
        for (const CalendarObjectRepository::ReadResult &readResult : repository.readObjects())
        {
            if (!readResult.isOk())
            {
                qWarning() << "Skipping calendar item" << collection.id << readResult.object.storage.href
                           << storageStatusName(readResult.status);
                if (readFailures)
                {
                    readFailures->append(readFailureForCalendarItem(collection.id, readResult));
                }
                continue;
            }
            const CalendarObject &object = readResult.object;
            if (!CalendarObjectUtils::isSupportedCalendar(CalendarSnapshot::calendarForObject(object)))
            {
                continue;
            }
            appointmentList.append(occurrencesForObject(object, rangeStart, rangeEnd));
        }
    }
    return appointmentList;
}

QList<AppointmentOccurrence> AppointmentReader::appointmentOccurrencesOnDate(const QDate &diaryDate,
                                                                             QList<ReadFailure> *readFailures) const
{
    return appointmentOccurrencesInDateRange(diaryDate, diaryDate, readFailures);
}
