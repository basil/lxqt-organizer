#include "eventreader.h"

#include "calendaritemstore.h"
#include "eventoccurrences.h"
#include "calendareditormapper.h"
#include "calendarobjectrepository.h"
#include "calendarvalidation.h"
#include "storagelog.h"
#include "vdirioscheduler.h"
#include "vdiritemrepository.h"

#include <QDebug>
#include <QMutexLocker>

#include <KCalendarCore/Todo>

#include <algorithm>
#include <vector>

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

bool eventStartsBefore(const EventOccurrence &first, const EventOccurrence &second)
{
    return first.start.time() < second.start.time();
}

bool sameOccurrence(const EventOccurrence &first, const EventOccurrence &second)
{
    return first.ref.storage.collectionId == second.ref.storage.collectionId &&
           first.ref.storage.href == second.ref.storage.href && first.ref.uid == second.ref.uid &&
           first.start == second.start;
}

bool calendarItemMatchesText(const CalendarObjectDisplaySummary &item, const QString &needleLower)
{
    for (const QString &text : item.searchableText)
    {
        if (text.toLower().contains(needleLower))
        {
            return true;
        }
    }
    return false;
}

} // namespace

EventReader::EventReader(const CollectionService &collections, const VdirIoScheduler &vdirIo)
    : m_collections(collections)
    , m_calendarItems(std::make_unique<CalendarItemStore>(collections, vdirIo))
{}

EventReader::~EventReader() = default;

EventFields EventReader::defaultEventEditorData(const QDate &date, const QLocale &locale) const
{
    return CalendarEditorMapper::defaultEvent(date, locale);
}

EventFields EventReader::editorDataForOccurrence(const EventOccurrence &event,
                                                       const QLocale &locale) const
{
    return CalendarEditorMapper::fromEventOccurrence(event, locale);
}

QList<EventOccurrence> EventReader::occurrencesForObject(const CalendarObject &object,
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

    const QList<EventOccurrence> occurrences = EventOccurrences::occurrenceSnapshots(
        CalendarSnapshot::calendarForObject(object), object.storage, object.uid, rangeStart, rangeEnd);
    {
        QMutexLocker locker(&m_occurrenceCacheMutex);
        while (m_occurrenceCache.size() >= MaxOccurrenceCacheEntries && !m_occurrenceCacheLru.isEmpty())
        {
            m_occurrenceCache.remove(m_occurrenceCacheLru.takeFirst());
        }
        m_occurrenceCache.insert(cacheKey, occurrences);
        m_occurrenceCacheLru.removeAll(cacheKey);
        m_occurrenceCacheLru.append(cacheKey);
    }
    return occurrences;
}

void EventReader::clearCache() const
{
    QMutexLocker locker(&m_occurrenceCacheMutex);
    m_occurrenceCache.clear();
    m_occurrenceCacheLru.clear();
}

void EventReader::clearCacheForCollections(const QSet<QString> &collectionIds) const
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

void EventReader::invalidateItem(const ItemKey &item) const
{
    if (!item.isValid())
    {
        return;
    }

    QMutexLocker locker(&m_occurrenceCacheMutex);
    for (auto it = m_occurrenceCache.begin(); it != m_occurrenceCache.end();)
    {
        if (it.key().item == item)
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

QList<CalendarObject> EventReader::calendarObjectSummaries(QList<ReadFailure> *readFailures,
                                                                 const std::function<bool()> &stopRequested) const
{
    QList<CalendarObject> items;
    for (const Collection &collection : m_collections.calendarList())
    {
        if (stopRequested && stopRequested())
        {
            break;
        }
        const std::shared_ptr<CalendarObjectRepository> repository = m_calendarItems->repositoryForCollection(collection);
        if (!repository->isValid())
        {
            continue;
        }
        for (const CalendarObjectRepository::ReadResult &readResult : repository->readObjects())
        {
            if (!readResult.isOk())
            {
                qWarning(storageLog) << "Skipping calendar item" << collection.id << readResult.object.storage.href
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

EventOccurrence EventReader::eventSeriesSnapshot(const OccurrenceRef &occurrence) const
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

    const std::shared_ptr<CalendarObjectRepository> repository = m_calendarItems->repositoryForCollection(*collection);
    if (!repository->isValid())
    {
        return {};
    }
    const CalendarObjectRepository::ReadResult readResult =
        repository->readCurrentObject(occurrence.storage.href, occurrence.storage.etag);
    if (!readResult.isOk())
    {
        return {};
    }

    const CalendarObject storedObject = readResult.object;
    const KCalendarCore::MemoryCalendar::Ptr calendar = CalendarSnapshot::calendarForObject(storedObject);
    if (!CalendarValidation::isSupportedCalendar(calendar))
    {
        return {};
    }

    const QString uid = !occurrence.uid.isEmpty() && calendarContainsUid(calendar, occurrence.uid)
                            ? occurrence.uid
                            : CalendarValidation::calendarUid(calendar, occurrence.uid);
    if (uid.isEmpty())
    {
        return {};
    }

    KCalendarCore::Event::Ptr event;
    for (const KCalendarCore::Event::Ptr &candidate : calendar->events())
    {
        if (!candidate.isNull() && candidate->uid() == uid && !candidate->hasRecurrenceId())
        {
            event = candidate;
            break;
        }
    }
    if (event.isNull())
    {
        return {};
    }

    EventOccurrence series;
    series.ref.storage = storedObject.storage;
    series.ref.uid = uid;
    series.start = event->dtStart();
    series.end = event->dtEnd().isValid() ? event->dtEnd() : event->dtStart();
    series.display = CalendarSnapshot::eventDisplaySnapshotFromEvent(event, {}, series.start, series.end);
    return series;
}

QList<EventOccurrence>
EventReader::eventOccurrencesInDateRange(const QDate &rangeStart,
                                                     const QDate &rangeEnd,
                                                     QList<ReadFailure> *readFailures,
                                                     const std::function<bool()> &stopRequested) const
{
    QList<EventOccurrence> eventList;
    if (!rangeStart.isValid() || !rangeEnd.isValid() || rangeEnd < rangeStart)
    {
        return eventList;
    }

    for (const Collection &collection : m_collections.calendarList())
    {
        if (stopRequested && stopRequested())
        {
            break;
        }
        const std::shared_ptr<CalendarObjectRepository> repository = m_calendarItems->repositoryForCollection(collection);
        if (!repository->isValid())
        {
            continue;
        }
        for (const CalendarObjectRepository::ReadResult &readResult : repository->readObjects())
        {
            if (!readResult.isOk())
            {
                qWarning(storageLog) << "Skipping calendar item" << collection.id << readResult.object.storage.href
                                     << storageStatusName(readResult.status);
                if (readFailures)
                {
                    readFailures->append(readFailureForCalendarItem(collection.id, readResult));
                }
                continue;
            }
            const CalendarObject &object = readResult.object;
            if (!CalendarValidation::isSupportedCalendar(CalendarSnapshot::calendarForObject(object)))
            {
                continue;
            }
            eventList.append(occurrencesForObject(object, rangeStart, rangeEnd));
        }
    }
    return eventList;
}

QList<EventOccurrence> EventReader::eventOccurrencesOnDate(const QDate &diaryDate,
                                                                             QList<ReadFailure> *readFailures) const
{
    return eventOccurrencesInDateRange(diaryDate, diaryDate, readFailures);
}

std::optional<EventOccurrence>
EventReader::searchOccurrences(const QString &needle,
                                     const QDate &anchor,
                                     SearchDirection direction,
                                     const EventOccurrence &current,
                                     const std::function<bool(const QString &collectionId)> &isCollectionVisible) const
{
    const QString needleLower = needle.toLower();
    if (needleLower.isEmpty())
    {
        return std::nullopt;
    }

    std::vector<CalendarObject> matchingItems;
    for (const CalendarObject &item : calendarObjectSummaries())
    {
        const CalendarObjectDisplaySummary display = CalendarSnapshot::calendarObjectDisplaySummary(item);
        const bool visible = !isCollectionVisible || isCollectionVisible(item.storage.collectionId);
        if (visible && calendarItemMatchesText(display, needleLower))
        {
            matchingItems.push_back(item);
        }
    }
    if (matchingItems.empty())
    {
        return std::nullopt;
    }

    auto matchingOccurrences = [this, &matchingItems](const QDate &windowStart, const QDate &windowEnd) {
        QList<EventOccurrence> results;
        for (const CalendarObject &item : matchingItems)
        {
            results.append(occurrencesForObject(item, windowStart, windowEnd));
        }
        std::sort(results.begin(),
                  results.end(),
                  [](const EventOccurrence &first, const EventOccurrence &second) {
                      const QDate firstDate = first.start.date();
                      const QDate secondDate = second.start.date();
                      if (firstDate != secondDate)
                      {
                          return firstDate < secondDate;
                      }
                      return eventStartsBefore(first, second);
                  });
        return results;
    };

    const bool forward = direction == SearchDirection::Forward;
    const bool haveCurrent = CalendarSnapshot::hasEventSnapshot(current);
    const QDate startDate = anchor.isValid() ? anchor : QDate::currentDate();

    QList<EventOccurrence> sameDay = matchingOccurrences(startDate, startDate);
    if (!sameDay.isEmpty())
    {
        int startIndex = forward ? 0 : sameDay.size() - 1;
        for (int i = 0; i < sameDay.size(); ++i)
        {
            if (haveCurrent && sameOccurrence(sameDay[i], current))
            {
                startIndex = forward ? i + 1 : i - 1;
                break;
            }
        }

        const int step = forward ? 1 : -1;
        for (int i = startIndex; i >= 0 && i < sameDay.size(); i += step)
        {
            return sameDay[i];
        }
    }

    const QDate scanBoundary = forward ? startDate.addYears(10) : startDate.addYears(-10);
    QDate cursor = forward ? startDate.addDays(1) : startDate.addDays(-1);
    int span = 1;
    while (forward ? cursor <= scanBoundary : cursor >= scanBoundary)
    {
        QDate windowStart;
        QDate windowEnd;
        if (forward)
        {
            windowStart = cursor;
            windowEnd = cursor.addDays(span - 1);
            if (windowEnd > scanBoundary)
            {
                windowEnd = scanBoundary;
            }
        }
        else
        {
            windowEnd = cursor;
            windowStart = cursor.addDays(-(span - 1));
            if (windowStart < scanBoundary)
            {
                windowStart = scanBoundary;
            }
        }

        QList<EventOccurrence> windowList = matchingOccurrences(windowStart, windowEnd);
        if (!forward)
        {
            std::reverse(windowList.begin(), windowList.end());
        }
        if (!windowList.isEmpty())
        {
            return windowList.constFirst();
        }

        if (forward)
        {
            cursor = windowEnd.addDays(1);
        }
        else
        {
            cursor = windowStart.addDays(-1);
        }
        if (span < 4096)
        {
            span *= 2;
        }
    }

    return std::nullopt;
}
