#ifndef EVENTREADER_H
#define EVENTREADER_H

#include "calendareditordata.h"
#include "calendarsnapshot.h"
#include "collectionservice.h"
#include "storageresult.h"

#include <QDate>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QSet>

#include <functional>
#include <memory>
#include <optional>

class VdirIoScheduler;
class CalendarItemStore;

// @thread any-thread-with-mutex; occurrence cache mutations are mutex-protected.
class EventReader
{
public:
    enum class SearchDirection
    {
        Forward,
        Backward
    };

    explicit EventReader(const CollectionService &collections, const VdirIoScheduler &vdirIo);
    ~EventReader();

    EventFields defaultEventEditorData(const QDate &date, const QLocale &locale) const;
    EventFields editorDataForOccurrence(const EventOccurrence &event, const QLocale &locale) const;
    QList<CalendarObject> calendarObjectSummaries(QList<ReadFailure> *readFailures = nullptr,
                                                  const std::function<bool()> &stopRequested = {}) const;
    EventOccurrence eventSeriesSnapshot(const OccurrenceRef &occurrence) const;
    QList<EventOccurrence>
    eventOccurrencesInDateRange(const QDate &rangeStart,
                                      const QDate &rangeEnd,
                                      QList<ReadFailure> *readFailures = nullptr,
                                      const std::function<bool()> &stopRequested = {}) const;
    QList<EventOccurrence> eventOccurrencesOnDate(const QDate &diaryDate,
                                                              QList<ReadFailure> *readFailures = nullptr) const;
    std::optional<EventOccurrence>
    searchOccurrences(const QString &needle,
                      const QDate &anchor,
                      SearchDirection direction,
                      const EventOccurrence &current,
                      const std::function<bool(const QString &collectionId)> &isCollectionVisible) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;
    void invalidateItem(const ItemKey &item) const;

private:
    static constexpr qsizetype MaxOccurrenceCacheEntries = 256;

    struct OccurrenceCacheKey
    {
        ItemKey item;
        QString uid;
        QDate rangeStart;
        QDate rangeEnd;

        bool operator==(const OccurrenceCacheKey &other) const
        {
            return item == other.item && uid == other.uid && rangeStart == other.rangeStart &&
                   rangeEnd == other.rangeEnd;
        }

        friend size_t qHash(const OccurrenceCacheKey &key, size_t seed = 0)
        {
            seed = qHash(key.item, seed);
            seed = qHash(key.uid, seed);
            seed = qHash(key.rangeStart, seed);
            return qHash(key.rangeEnd, seed);
        }
    };

    QList<EventOccurrence>
    occurrencesForObject(const CalendarObject &object, const QDate &rangeStart, const QDate &rangeEnd) const;

    const CollectionService &m_collections;
    std::unique_ptr<CalendarItemStore> m_calendarItems;
    // Occurrence expansion is memoized from const read methods and guarded so
    // views can share the reader without racing the cache.
    mutable QHash<OccurrenceCacheKey, QList<EventOccurrence>> m_occurrenceCache;
    mutable QList<OccurrenceCacheKey> m_occurrenceCacheLru;
    // Leaf cache mutex: must not call out while held.
    mutable QMutex m_occurrenceCacheMutex;
};

#endif // EVENTREADER_H
