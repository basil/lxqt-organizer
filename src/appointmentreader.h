#ifndef APPOINTMENTREADER_H
#define APPOINTMENTREADER_H

#include "calendareditordata.h"
#include "calendarsnapshot.h"
#include "collectionservice.h"
#include "storageoperationresult.h"

#include <QDate>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QSet>

class VdirIoScheduler;

// @thread any-thread-with-mutex; occurrence cache mutations are mutex-protected.
class AppointmentReader
{
public:
    explicit AppointmentReader(const CollectionService &collections, const VdirIoScheduler &vdirIo);

    EventFields defaultAppointmentEditorData(const QDate &date, const QLocale &locale) const;
    EventFields editorDataForOccurrence(const AppointmentOccurrence &appointment, const QLocale &locale) const;
    QList<CalendarObject> calendarObjectSummaries(QList<ReadFailure> *readFailures = nullptr) const;
    AppointmentOccurrence appointmentSeriesSnapshot(const OccurrenceRef &occurrence) const;
    QList<AppointmentOccurrence> appointmentOccurrencesInDateRange(const QDate &rangeStart,
                                                                   const QDate &rangeEnd,
                                                                   QList<ReadFailure> *readFailures = nullptr) const;
    QList<AppointmentOccurrence> appointmentOccurrencesOnDate(const QDate &diaryDate,
                                                              QList<ReadFailure> *readFailures = nullptr) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;

private:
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

    QList<AppointmentOccurrence>
    occurrencesForObject(const CalendarObject &object, const QDate &rangeStart, const QDate &rangeEnd) const;

    const CollectionService &m_collections;
    const VdirIoScheduler &m_vdirIo;
    // Occurrence expansion is memoized from const read methods and guarded so
    // views/reminders/printing can share the reader without racing the cache.
    mutable QHash<OccurrenceCacheKey, QList<AppointmentOccurrence>> m_occurrenceCache;
    mutable QList<OccurrenceCacheKey> m_occurrenceCacheLru;
    // Leaf cache mutex: must not call out while held.
    mutable QMutex m_occurrenceCacheMutex;
};

#endif // APPOINTMENTREADER_H
