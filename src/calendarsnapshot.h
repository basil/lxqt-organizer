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

#include <optional>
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

template <typename T> class Snapshot
{
public:
    // Snapshot factories deep-clone KF6 objects before freezing the handle.
    Snapshot() = default;

    explicit Snapshot(const QSharedPointer<const T> &value)
        : m_value(value)
    {}

    bool isNull() const { return m_value.isNull(); }

    explicit operator bool() const { return !isNull(); }

    const T *operator->() const { return m_value.data(); }

    const T &operator*() const { return *m_value; }

private:
    QSharedPointer<const T> m_value;
};

using CalendarPtr = Snapshot<KCalendarCore::MemoryCalendar>;
using EventPtr = Snapshot<KCalendarCore::Event>;
using TodoPtr = Snapshot<KCalendarCore::Todo>;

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
    using PayloadValue =
        std::variant<CalendarSnapshot::CalendarPtr, CalendarSnapshot::EventPtr, CalendarSnapshot::TodoPtr>;

    StorageRef storage;
    QString uid;
    std::optional<PayloadValue> payload;
};

struct OccurrenceRef
{
    StorageRef storage;
    QString uid;
    QDateTime recurrenceId;

    bool isValid() const { return storage.isValid() && !uid.isEmpty(); }
};

struct AppointmentOccurrence
{
    OccurrenceRef ref;
    AppointmentDisplaySnapshot display;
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
CalendarObject calendarObjectSnapshot(const StorageRef &storage,
                                      const QString &uid,
                                      const MutableCalendarPtr &calendar,
                                      PayloadShape shape);
QString firstAttachmentUri(const MutableEventPtr &event);
CalendarObjectDisplaySummary calendarObjectDisplaySummary(const CalendarObject &item);
AppointmentDisplaySnapshot appointmentDisplaySnapshotFromEvent(const MutableEventPtr &event,
                                                               const CollectionSummary &collection,
                                                               const QDateTime &start,
                                                               const QDateTime &end);
AppointmentDisplaySnapshot appointmentDisplaySnapshot(const AppointmentOccurrence &appointment);
AppointmentDisplaySnapshot appointmentDisplaySnapshot(const AppointmentOccurrence &appointment,
                                                      const CollectionSummary &collection);
bool hasAppointmentSnapshot(const AppointmentOccurrence &appointment);
QList<AppointmentDisplaySnapshot> appointmentDisplaySnapshots(const QList<AppointmentOccurrence> &appointments);
TaskDisplaySnapshot taskDisplaySnapshot(const TaskSnapshot &task);
TaskDisplaySnapshot taskDisplaySnapshot(const TaskSnapshot &task, const CollectionSummary &collection);
CalendarUtils::RecurrenceRule taskRecurrenceRule(const TaskSnapshot &task, const QDate &defaultEndDate, int weekStart);
QList<TaskDisplaySnapshot> taskDisplaySnapshots(const QList<TaskSnapshot> &tasks);
AppointmentOccurrence cloneAppointmentOccurrence(const AppointmentOccurrence &appointment);
QList<AppointmentOccurrence> cloneAppointmentOccurrences(const QList<AppointmentOccurrence> &appointments);
TaskSnapshot cloneTaskSnapshot(const TaskSnapshot &task);
TaskSnapshot taskSnapshotWithCompleted(const TaskSnapshot &task, bool completed);
TaskSnapshot taskSnapshotWithSummary(const TaskSnapshot &task, const QString &summary);
QList<TaskSnapshot> cloneTaskSnapshots(const QList<TaskSnapshot> &tasks);

} // namespace CalendarSnapshot

#endif // CALENDARSNAPSHOT_H
