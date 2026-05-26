#include "calendarobjectrepository.h"

#include "calendarvalidation.h"
#include "icalcodec.h"
#include "vdiritemrepository.h"

#include <KCalendarCore/Todo>

namespace {

struct SerializedCalendar
{
    StorageStatus status = StorageStatus::IoError;
    QString text;
    KCalendarCore::MemoryCalendar::Ptr calendar;
};

KCalendarCore::MemoryCalendar::Ptr
calendarCopyWithUid(const KCalendarCore::MemoryCalendar::Ptr &source, const QString &uid, bool replaceExistingUid)
{
    // VJOURNAL is not modeled by the app and would round-trip lossy.
    if (source.isNull() || !source->journals().isEmpty())
    {
        return {};
    }

    KCalendarCore::MemoryCalendar::Ptr calendar =
        KCalendarCore::MemoryCalendar::Ptr(new KCalendarCore::MemoryCalendar(source->timeZone()));
    for (const KCalendarCore::Event::Ptr &event : source->events())
    {
        if (event.isNull())
        {
            continue;
        }
        KCalendarCore::Event::Ptr copy(event->clone());
        if (copy.isNull())
        {
            return {};
        }
        if (copy->uid().isEmpty() || replaceExistingUid)
        {
            copy->setUid(uid);
        }
        if (!calendar->addEvent(copy))
        {
            return {};
        }
    }
    for (const KCalendarCore::Todo::Ptr &todo : source->rawTodos())
    {
        if (todo.isNull())
        {
            continue;
        }
        KCalendarCore::Todo::Ptr copy(todo->clone());
        if (copy.isNull())
        {
            return {};
        }
        if (copy->uid().isEmpty() || replaceExistingUid)
        {
            copy->setUid(uid);
        }
        if (!calendar->addTodo(copy))
        {
            return {};
        }
    }
    return calendar;
}

QString firstCalendarUid(const KCalendarCore::MemoryCalendar::Ptr &calendar, const QString &fallback)
{
    QString uid = fallback;
    if (calendar.isNull())
    {
        return uid;
    }
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (!event.isNull() && uid.isEmpty() && !event->uid().isEmpty())
        {
            uid = event->uid();
            break;
        }
    }
    for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
    {
        if (!todo.isNull() && uid.isEmpty() && !todo->uid().isEmpty())
        {
            uid = todo->uid();
            break;
        }
    }
    return uid;
}

SerializedCalendar serializeCalendar(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    SerializedCalendar result;
    if (calendar.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const QString serialized = ICalCodec::serialize(calendar);
    if (serialized.isEmpty())
    {
        result.status = StorageStatus::ParseError;
        return result;
    }

    result.status = StorageStatus::Ok;
    result.text = serialized;
    result.calendar = calendar;
    return result;
}

} // namespace

CalendarObjectRepository::CalendarObjectRepository(const Collection &collection, const VdirIoScheduler &vdirIo)
    : m_items(collection, vdirIo)
{}

Collection CalendarObjectRepository::collection() const
{
    return m_items.collection();
}

void CalendarObjectRepository::updateCollection(const Collection &collection)
{
    m_items.updateCollection(collection);
}

bool CalendarObjectRepository::isValid() const
{
    return m_items.isValid();
}

QList<CalendarObjectRepository::ObjectIndexEntry> CalendarObjectRepository::objectIndex() const
{
    QList<ObjectIndexEntry> result;
    for (const ReadResult &readResult : readObjects())
    {
        if (readResult.isOk())
        {
            result.append(ObjectIndexEntry{readResult.object.storage, readResult.object.uid});
        }
    }
    return result;
}

StorageStatus
CalendarObjectRepository::checkCurrentItem(const QString &href, const QString &expectedEtag, StorageRef *storage) const
{
    return m_items.checkCurrentItem(href, expectedEtag, storage);
}

CalendarObjectRepository::ReadResult CalendarObjectRepository::readCurrentObject(const QString &href,
                                                                                 const QString &expectedEtag) const
{
    ReadResult result;
    result.object.storage = StorageRef{m_items.collection().id, href, expectedEtag};

    const VdirItemRepository::ReadItemResult current = m_items.readCurrentItem(href, expectedEtag);
    result.object.storage = current.storage;
    if (!current.isOk())
    {
        result.status = current.status;
        return result;
    }

    const KCalendarCore::MemoryCalendar::Ptr parsedCalendar = ICalCodec::parse(current.item.content);
    if (parsedCalendar.isNull())
    {
        result.status = StorageStatus::ParseError;
        return result;
    }
    if (!CalendarValidation::isSupportedCalendar(parsedCalendar))
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const QString uid = CalendarValidation::calendarUid(parsedCalendar, QString());
    result.object = CalendarSnapshot::calendarObjectSnapshot(
        current.storage, uid, parsedCalendar, CalendarSnapshot::PayloadShape::Auto);
    result.status = StorageStatus::Ok;
    return result;
}

QList<CalendarObjectRepository::ReadResult> CalendarObjectRepository::readObjects() const
{
    QList<ReadResult> result;
    if (!isValid())
    {
        ReadResult readResult;
        readResult.status = StorageStatus::IoError;
        result.append(readResult);
        return result;
    }

    for (const VdirItemRepository::ItemState &state : m_items.itemStates())
    {
        result.append(readCurrentObject(state.href, state.etag));
    }
    return result;
}

QString CalendarObjectRepository::hrefForUid(const QString &uid) const
{
    return m_items.hrefForUid(uid);
}

StorageStatus CalendarObjectRepository::create(const QString &href, const QString &text, QString *etag) const
{
    return m_items.create(href, text, etag);
}

StorageStatus CalendarObjectRepository::replace(const QString &href,
                                                const QString &text,
                                                const QString &expectedEtag,
                                                QString *newEtag) const
{
    return m_items.replace(href, text, expectedEtag, newEtag);
}

StorageStatus CalendarObjectRepository::remove(const StorageRef &storage) const
{
    return m_items.remove(storage);
}

StorageResult<CalendarObject> CalendarObjectRepository::createCalendar(const QString &href, CalendarObject object) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;

    const SerializedCalendar serialized = serializeCalendar(CalendarSnapshot::calendarForObject(object));
    if (serialized.status != StorageStatus::Ok)
    {
        result.status = serialized.status;
        return result;
    }

    QString etag;
    const StorageStatus createStatus = create(href, serialized.text, &etag);
    if (createStatus != StorageStatus::Ok)
    {
        result.status = createStatus;
        return result;
    }

    result.status = StorageStatus::Ok;
    result.snapshot.storage = StorageRef{m_items.collection().id, href, etag};
    result.snapshot.uid = CalendarValidation::calendarUid(serialized.calendar, object.uid);
    result.snapshot = CalendarSnapshot::calendarObjectSnapshot(
        result.snapshot.storage, result.snapshot.uid, serialized.calendar, CalendarSnapshot::PayloadShape::Auto);
    return result;
}

StorageResult<CalendarObject> CalendarObjectRepository::addObject(CalendarObject object) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;

    if (!isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }
    if (!CalendarSnapshot::hasCalendarObjectPayload(object))
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const QString originalUid = firstCalendarUid(CalendarSnapshot::calendarForObject(object), object.uid);
    const bool generatedUid = originalUid.isEmpty() && object.storage.href.isEmpty();
    if (!generatedUid && originalUid.isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const int attempts = generatedUid ? 2 : 1;

    StorageResult<CalendarObject> createResult;
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        const QString uid = generatedUid ? Vdir::randomUid() : originalUid;
        if (uid.isEmpty())
        {
            result.status = StorageStatus::Unsupported;
            return result;
        }

        const KCalendarCore::MemoryCalendar::Ptr calendar =
            calendarCopyWithUid(CalendarSnapshot::calendarForObject(object), uid, generatedUid);
        CalendarObject candidate = object;
        candidate.uid = uid;
        candidate = CalendarSnapshot::calendarObjectSnapshot(
            candidate.storage, candidate.uid, calendar, CalendarSnapshot::PayloadShape::Auto);
        const QString href = object.storage.href.isEmpty() ? hrefForUid(uid) : object.storage.href;
        createResult = createCalendar(href, candidate);
        if (createResult.status == StorageStatus::Ok)
        {
            break;
        }
        if (createResult.status != StorageStatus::Conflict)
        {
            return createResult;
        }
    }
    if (createResult.status != StorageStatus::Ok)
    {
        createResult.status = StorageStatus::Conflict;
    }
    return createResult;
}

StorageResult<CalendarObject>
CalendarObjectRepository::replaceCalendar(const QString &href, CalendarObject object, const QString &expectedEtag) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;

    const SerializedCalendar serialized = serializeCalendar(CalendarSnapshot::calendarForObject(object));
    if (serialized.status != StorageStatus::Ok)
    {
        result.status = serialized.status;
        return result;
    }

    QString newEtag;
    const StorageStatus replaceStatus = replace(href, serialized.text, expectedEtag, &newEtag);
    if (replaceStatus != StorageStatus::Ok)
    {
        result.status = replaceStatus;
        return result;
    }

    result.status = StorageStatus::Ok;
    result.snapshot.storage = StorageRef{m_items.collection().id, href, newEtag};
    result.snapshot.uid = CalendarValidation::calendarUid(serialized.calendar, object.uid);
    result.snapshot = CalendarSnapshot::calendarObjectSnapshot(
        result.snapshot.storage, result.snapshot.uid, serialized.calendar, CalendarSnapshot::PayloadShape::Auto);
    return result;
}

StorageResult<CalendarObject> CalendarObjectRepository::replaceObject(CalendarObject object) const
{
    StorageResult<CalendarObject> result;
    result.snapshot = object;

    if (!isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }
    if (object.storage.href.isEmpty() || !CalendarSnapshot::hasCalendarObjectPayload(object))
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const QString fallbackUid = object.uid;
    if (fallbackUid.isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    const KCalendarCore::MemoryCalendar::Ptr calendar =
        calendarCopyWithUid(CalendarSnapshot::calendarForObject(object), fallbackUid, false);
    if (calendar.isNull())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }
    object = CalendarSnapshot::calendarObjectSnapshot(
        object.storage, object.uid, calendar, CalendarSnapshot::PayloadShape::Auto);

    return replaceCalendar(object.storage.href, object, object.storage.etag);
}
