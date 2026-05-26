#ifndef EVENTSERVICE_H
#define EVENTSERVICE_H

#include "calendarsnapshot.h"
#include "calendareditordata.h"
#include "collectionservice.h"
#include "itemidentity.h"
#include "storageresult.h"

#include <QList>
#include <QFuture>
#include <QSet>
#include <QString>

#include <memory>

class VdirIoScheduler;
class EventReader;

// @thread any-thread; caches live behind store mutexes and writes use VdirIoScheduler.
class EventService
{
public:
    using EventAddResult = StorageResult<CalendarObject>;
    using EventUpdateResult = StorageResult<CalendarObject>;
    using EventMoveResult = StorageMoveResult<CalendarObject>;

    explicit EventService(const CollectionService &collections, const VdirIoScheduler &vdirIo);
    ~EventService();

    EventAddResult addEvent(const EventFields &event) const;
    EventUpdateResult updateEvent(const EventOccurrence &currentOccurrence,
                                              const EventFields &event) const;
    EventMoveResult moveEvent(const EventOccurrence &currentOccurrence,
                                          const EventFields &event,
                                          const QString &destinationCollectionId) const;
    StorageStatus deleteEvent(const OccurrenceRef &occurrence) const;
    // Async methods submit storage work directly to VdirIoScheduler.
    QFuture<EventAddResult> addEventAsync(const EventFields &event) const;
    QFuture<EventUpdateResult> updateEventAsync(const EventOccurrence &currentOccurrence,
                                                            const EventFields &event) const;
    QFuture<EventMoveResult> moveEventAsync(const EventOccurrence &currentOccurrence,
                                                        const EventFields &event,
                                                        const QString &destinationCollectionId) const;
    QFuture<StorageStatus> deleteEventAsync(const OccurrenceRef &occurrence) const;
    void clearCache() const;
    void clearCacheForCollections(const QSet<QString> &collectionIds) const;
    void retainRepositoriesForCollections(const QList<Collection> &collections) const;
    void setEventReader(const EventReader *reader);

private:
    class Impl;
    void invalidateReaderItem(const StorageRef &storage) const;
    EventMoveResult moveEventObject(const EventOccurrence &currentOccurrence,
                                          const EventFields &event,
                                          const QString &destinationCollectionId) const;
    std::unique_ptr<Impl> m_impl;
};

#endif // EVENTSERVICE_H
