#ifndef CALENDARSNAPSHOT_H
#define CALENDARSNAPSHOT_H

#include "calendardisplaysnapshot.h"
#include "itemidentity.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QSharedPointer>
#include <QString>
#include <QTimeZone>

#include <variant>

namespace KCalendarCore {
class Event;
class MemoryCalendar;
class Todo;
} // namespace KCalendarCore

namespace CalendarSnapshot {

using MutableCalendarPtr = QSharedPointer<KCalendarCore::MemoryCalendar>;
using MutableEventPtr = QSharedPointer<KCalendarCore::Event>;
using MutableTodoPtr = QSharedPointer<KCalendarCore::Todo>;

template <typename T> class ConstHandle
{
public:
    // Snapshot factories deep-clone KF6 objects before freezing the handle.
    ConstHandle() = default;

    explicit ConstHandle(const QSharedPointer<const T> &value)
        : m_value(value)
    {}

    bool isNull() const { return m_value.isNull(); }

    explicit operator bool() const { return !isNull(); }

    const T *operator->() const { return m_value.data(); }

    const T &operator*() const { return *m_value; }

private:
    QSharedPointer<const T> m_value;
};

using CalendarPtr = ConstHandle<KCalendarCore::MemoryCalendar>;
using EventPtr = ConstHandle<KCalendarCore::Event>;
using TodoPtr = ConstHandle<KCalendarCore::Todo>;
using CalendarPayload = std::variant<std::monostate, CalendarPtr, EventPtr, TodoPtr>;

enum class PayloadShape
{
    // Infer intentionally switches a single event/todo item to Calendar when
    // the stored item also contains exceptions or mixed incidence payloads.
    Auto,
    Calendar,
    Event,
    Todo
};

CalendarPtr calendarSnapshot(const MutableCalendarPtr &calendar);
EventPtr eventSnapshot(const MutableEventPtr &event);
TodoPtr todoSnapshot(const MutableTodoPtr &todo);

} // namespace CalendarSnapshot

struct CalendarObject
{
    StorageRef storage;
    QString uid;
    CalendarSnapshot::CalendarPayload payload;
};

struct OccurrenceRef
{
    StorageRef storage;
    QString uid;

    bool isValid() const { return storage.isValid() && !uid.isEmpty(); }
};

struct EventOccurrence
{
    OccurrenceRef ref;
    EventDisplaySnapshot display;
    QDateTime start;
    QDateTime end;
};

struct TaskSnapshot
{
    StorageRef storage;
    QString uid;
    CalendarSnapshot::TodoPtr todo;
};

namespace CalendarSnapshot {

bool hasCalendarObjectPayload(const CalendarObject &item);
PayloadShape payloadShape(const CalendarObject &item);
MutableCalendarPtr calendarForObject(const CalendarObject &item);
MutableCalendarPtr mutableCalendarForObject(const CalendarObject &item);
CalendarObject calendarObjectSnapshot(const StorageRef &storage,
                                      const QString &uid,
                                      const MutableCalendarPtr &calendar,
                                      PayloadShape shape);
QString firstAttachmentUri(const MutableEventPtr &event);
CalendarObjectDisplaySummary calendarObjectDisplaySummary(const CalendarObject &item);
EventDisplaySnapshot eventDisplaySnapshotFromEvent(const MutableEventPtr &event,
                                                               const CollectionSummary &collection,
                                                               const QDateTime &start,
                                                               const QDateTime &end);
EventDisplaySnapshot eventDisplaySnapshot(const EventOccurrence &event);
EventDisplaySnapshot eventDisplaySnapshot(const EventOccurrence &event,
                                                      const CollectionSummary &collection);
bool hasEventSnapshot(const EventOccurrence &event);
QList<EventDisplaySnapshot> eventDisplaySnapshots(const QList<EventOccurrence> &events);
TaskDisplaySnapshot taskDisplaySnapshot(const TaskSnapshot &task);
TaskDisplaySnapshot taskDisplaySnapshot(const TaskSnapshot &task, const CollectionSummary &collection);
QList<TaskDisplaySnapshot> taskDisplaySnapshots(const QList<TaskSnapshot> &tasks);
EventOccurrence cloneEventOccurrence(const EventOccurrence &event);
QList<EventOccurrence> cloneEventOccurrences(const QList<EventOccurrence> &events);
TaskSnapshot cloneTaskSnapshot(const TaskSnapshot &task);
TaskSnapshot taskSnapshotWithCompleted(const TaskSnapshot &task, bool completed);
TaskSnapshot taskSnapshotWithSummary(const TaskSnapshot &task, const QString &summary);
QList<TaskSnapshot> cloneTaskSnapshots(const QList<TaskSnapshot> &tasks);

} // namespace CalendarSnapshot

#endif // CALENDARSNAPSHOT_H
