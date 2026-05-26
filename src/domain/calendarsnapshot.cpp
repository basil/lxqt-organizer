#include "calendarsnapshot.h"
#include "calendarsnapshot_p.h"

#include "contactsnapshot.h"
#include "contactutils.h"
#include "incidencefields.h"
#include "eventtimezone.h"

#include <QTimeZone>

#include <KCalendarCore/Event>
#include <KCalendarCore/MemoryCalendar>
#include <KCalendarCore/Todo>

namespace CalendarSnapshot {

KCalendarCore::Event::Ptr cloneEvent(const KCalendarCore::Event::Ptr &event)
{
    return event.isNull() ? KCalendarCore::Event::Ptr() : KCalendarCore::Event::Ptr(event->clone());
}

KCalendarCore::Event::Ptr cloneEvent(const EventPtr &event)
{
    return event.isNull() ? KCalendarCore::Event::Ptr() : KCalendarCore::Event::Ptr(event->clone());
}

KCalendarCore::Todo::Ptr cloneTodo(const KCalendarCore::Todo::Ptr &todo)
{
    return todo.isNull() ? KCalendarCore::Todo::Ptr() : KCalendarCore::Todo::Ptr(todo->clone());
}

KCalendarCore::Todo::Ptr cloneTodo(const TodoPtr &todo)
{
    return todo.isNull() ? KCalendarCore::Todo::Ptr() : KCalendarCore::Todo::Ptr(todo->clone());
}

KCalendarCore::MemoryCalendar::Ptr cloneCalendar(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    if (calendar.isNull())
    {
        return {};
    }

    KCalendarCore::MemoryCalendar::Ptr copy(new KCalendarCore::MemoryCalendar(calendar->timeZone()));
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (event.isNull())
        {
            continue;
        }
        const KCalendarCore::Event::Ptr eventCopy = cloneEvent(event);
        if (eventCopy.isNull() || !copy->addEvent(eventCopy))
        {
            return {};
        }
    }
    for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
    {
        if (todo.isNull())
        {
            continue;
        }
        const KCalendarCore::Todo::Ptr todoCopy = cloneTodo(todo);
        if (todoCopy.isNull() || !copy->addTodo(todoCopy))
        {
            return {};
        }
    }
    return copy;
}

KCalendarCore::MemoryCalendar::Ptr cloneCalendar(const CalendarPtr &calendar)
{
    if (calendar.isNull())
    {
        return {};
    }

    KCalendarCore::MemoryCalendar::Ptr copy(new KCalendarCore::MemoryCalendar(calendar->timeZone()));
    for (const KCalendarCore::Event::Ptr &event : calendar->events())
    {
        if (event.isNull())
        {
            continue;
        }
        const KCalendarCore::Event::Ptr eventCopy = cloneEvent(event);
        if (eventCopy.isNull() || !copy->addEvent(eventCopy))
        {
            return {};
        }
    }
    for (const KCalendarCore::Todo::Ptr &todo : calendar->rawTodos())
    {
        if (todo.isNull())
        {
            continue;
        }
        const KCalendarCore::Todo::Ptr todoCopy = cloneTodo(todo);
        if (todoCopy.isNull() || !copy->addTodo(todoCopy))
        {
            return {};
        }
    }
    return copy;
}

CalendarPtr calendarSnapshot(const KCalendarCore::MemoryCalendar::Ptr &calendar)
{
    return CalendarPtr(qSharedPointerConstCast<const KCalendarCore::MemoryCalendar>(cloneCalendar(calendar)));
}

EventPtr eventSnapshot(const KCalendarCore::Event::Ptr &event)
{
    return EventPtr(qSharedPointerConstCast<const KCalendarCore::Event>(cloneEvent(event)));
}

TodoPtr todoSnapshot(const KCalendarCore::Todo::Ptr &todo)
{
    return TodoPtr(qSharedPointerConstCast<const KCalendarCore::Todo>(cloneTodo(todo)));
}

bool hasCalendarObjectPayload(const CalendarObject &item)
{
    return !std::holds_alternative<std::monostate>(item.payload);
}

PayloadShape payloadShape(const CalendarObject &item)
{
    if (std::holds_alternative<CalendarPtr>(item.payload))
    {
        return PayloadShape::Calendar;
    }
    if (std::holds_alternative<EventPtr>(item.payload))
    {
        return PayloadShape::Event;
    }
    if (std::holds_alternative<TodoPtr>(item.payload))
    {
        return PayloadShape::Todo;
    }
    return PayloadShape::Auto;
}

KCalendarCore::MemoryCalendar::Ptr calendarForObject(const CalendarObject &item)
{
    if (!hasCalendarObjectPayload(item))
    {
        return {};
    }
    const PayloadShape shape = payloadShape(item);
    if (shape == PayloadShape::Calendar)
    {
        return cloneCalendar(std::get<CalendarPtr>(item.payload));
    }

    KCalendarCore::MemoryCalendar::Ptr calendar(new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));
    if (shape == PayloadShape::Event)
    {
        const KCalendarCore::Event::Ptr event = cloneEvent(std::get<EventPtr>(item.payload));
        if (event.isNull() || !calendar->addEvent(event))
        {
            return {};
        }
    }
    if (shape == PayloadShape::Todo)
    {
        const KCalendarCore::Todo::Ptr todo = cloneTodo(std::get<TodoPtr>(item.payload));
        if (todo.isNull() || !calendar->addTodo(todo))
        {
            return {};
        }
    }
    return calendar->events().isEmpty() && calendar->rawTodos().isEmpty() ? KCalendarCore::MemoryCalendar::Ptr()
                                                                          : calendar;
}

KCalendarCore::MemoryCalendar::Ptr mutableCalendarForObject(const CalendarObject &item)
{
    return calendarForObject(item);
}

CalendarObject calendarObjectSnapshot(const StorageRef &storage,
                                      const QString &uid,
                                      const KCalendarCore::MemoryCalendar::Ptr &calendar,
                                      PayloadShape shape)
{
    CalendarObject item;
    item.storage = storage;
    item.uid = uid;
    if (calendar.isNull())
    {
        return item;
    }
    if (!calendar->journals().isEmpty())
    {
        item.payload = calendarSnapshot(calendar);
        return item;
    }

    const KCalendarCore::Event::List events = calendar->events();
    const KCalendarCore::Todo::List todos = calendar->rawTodos();
    if (events.isEmpty() && todos.isEmpty())
    {
        return item;
    }
    if (shape == PayloadShape::Calendar)
    {
        item.payload = calendarSnapshot(calendar);
        return item;
    }
    if (shape == PayloadShape::Event)
    {
        if (events.size() == 1 && todos.isEmpty() && !events.constFirst().isNull())
        {
            item.payload = eventSnapshot(cloneEvent(events.constFirst()));
        }
        return item;
    }
    if (shape == PayloadShape::Todo)
    {
        if (todos.size() == 1 && events.isEmpty() && !todos.constFirst().isNull())
        {
            item.payload = todoSnapshot(cloneTodo(todos.constFirst()));
        }
        return item;
    }
    if (events.size() == 1 && todos.isEmpty() && !events.constFirst().isNull())
    {
        item.payload = eventSnapshot(cloneEvent(events.constFirst()));
        return item;
    }
    if (todos.size() == 1 && events.isEmpty() && !todos.constFirst().isNull())
    {
        item.payload = todoSnapshot(cloneTodo(todos.constFirst()));
        return item;
    }

    item.payload = calendarSnapshot(calendar);
    return item;
}

QString firstAttachmentUri(const KCalendarCore::Event::Ptr &event)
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

CalendarObjectDisplaySummary calendarObjectDisplaySummary(const CalendarObject &item)
{
    CalendarObjectDisplaySummary display;

    const KCalendarCore::MemoryCalendar::Ptr calendar = calendarForObject(item);
    if (!calendar.isNull())
    {
        for (const KCalendarCore::Event::Ptr &event : calendar->events())
        {
            if (event.isNull())
            {
                continue;
            }
            display.searchableText.append(event->summary());
            display.searchableText.append(event->location());
            display.searchableText.append(event->description());
        }
    }
    return display;
}

EventDisplaySnapshot eventDisplaySnapshotFromEvent(const KCalendarCore::Event::Ptr &event,
                                                               const CollectionSummary &collection,
                                                               const QDateTime &start,
                                                               const QDateTime &end)
{
    EventDisplaySnapshot display;
    display.collection = collection;
    display.start = start;
    display.end = end;
    if (event.isNull())
    {
        return display;
    }

    display.summary = event->summary();
    display.location = event->location();
    display.description = event->description();
    display.timeZoneId = EventTimeZone::timeZoneId(event);
    display.url = event->url();
    display.attachmentUri = firstAttachmentUri(event);
    display.priority = event->priority();
    display.highlightMode = CalendarUtils::highlightMode(event.dynamicCast<KCalendarCore::Incidence>());
    display.allDay = event->allDay();
    display.completed = CalendarUtils::isEventCompleted(event);
    return display;
}

EventDisplaySnapshot eventDisplaySnapshot(const EventOccurrence &event)
{
    return event.display;
}

EventDisplaySnapshot eventDisplaySnapshot(const EventOccurrence &event,
                                                      const CollectionSummary &collection)
{
    EventDisplaySnapshot display = event.display;
    display.collection = collection;
    return display;
}

bool hasEventSnapshot(const EventOccurrence &event)
{
    return event.ref.storage.isValid();
}

QList<EventDisplaySnapshot> eventDisplaySnapshots(const QList<EventOccurrence> &events)
{
    QList<EventDisplaySnapshot> displays;
    displays.reserve(events.size());
    for (const EventOccurrence &event : events)
    {
        displays.append(eventDisplaySnapshot(event));
    }
    return displays;
}

TaskDisplaySnapshot taskDisplaySnapshot(const TaskSnapshot &task)
{
    return taskDisplaySnapshot(task, {});
}

TaskDisplaySnapshot taskDisplaySnapshot(const TaskSnapshot &task, const CollectionSummary &collection)
{
    TaskDisplaySnapshot display;
    display.collection = collection;

    const KCalendarCore::Todo::Ptr todo = cloneTodo(task.todo);
    if (todo.isNull())
    {
        return display;
    }

    display.summary = todo->summary();
    display.description = todo->description();
    display.hasDue = todo->hasDueDate();
    display.due = display.hasDue ? todo->dtDue() : QDateTime();
    display.priority = todo->priority();
    display.highlightMode = CalendarUtils::highlightMode(todo.dynamicCast<KCalendarCore::Incidence>());
    display.completed = todo->isCompleted();
    return display;
}

ContactDisplaySnapshot contactDisplaySnapshot(const ContactSnapshot &contact)
{
    return contactDisplaySnapshot(contact, {});
}

ContactDisplaySnapshot contactDisplaySnapshot(const ContactSnapshot &contact, const CollectionSummary &collection)
{
    ContactDisplaySnapshot display;
    const KContacts::Addressee addressee = contact.addressee();
    const KContacts::Address preferredAddress = addressee.address(KContacts::Address::Pref);
    const KContacts::PhoneNumber preferredPhone = addressee.phoneNumber(KContacts::PhoneNumber::Pref);
    display.collection = collection;
    display.isEmpty = addressee.isEmpty();
    display.givenName = addressee.givenName();
    display.additionalName = addressee.additionalName();
    display.familyName = addressee.familyName();
    display.preferredEmail = addressee.preferredEmail();
    display.street = preferredAddress.street();
    display.district = ContactUtils::primaryDistrict(addressee);
    display.city = preferredAddress.locality();
    display.county = preferredAddress.region();
    display.postcode = preferredAddress.postalCode();
    display.country = preferredAddress.country();
    display.phoneNumber = preferredPhone.number();
    return display;
}

QList<TaskDisplaySnapshot> taskDisplaySnapshots(const QList<TaskSnapshot> &tasks)
{
    QList<TaskDisplaySnapshot> displays;
    displays.reserve(tasks.size());
    for (const TaskSnapshot &task : tasks)
    {
        displays.append(taskDisplaySnapshot(task));
    }
    return displays;
}

EventOccurrence cloneEventOccurrence(const EventOccurrence &event)
{
    EventOccurrence copy = event;
    return copy;
}

QList<EventOccurrence> cloneEventOccurrences(const QList<EventOccurrence> &events)
{
    QList<EventOccurrence> copies;
    copies.reserve(events.size());
    for (const EventOccurrence &event : events)
    {
        copies.append(cloneEventOccurrence(event));
    }
    return copies;
}

TaskSnapshot cloneTaskSnapshot(const TaskSnapshot &task)
{
    TaskSnapshot copy = task;
    return copy;
}

TaskSnapshot taskSnapshotWithCompleted(const TaskSnapshot &task, bool completed)
{
    TaskSnapshot copy = cloneTaskSnapshot(task);
    const KCalendarCore::Todo::Ptr todo = cloneTodo(copy.todo);
    if (!todo.isNull())
    {
        todo->setCompleted(completed);
        copy.todo = todoSnapshot(todo);
    }
    return copy;
}

TaskSnapshot taskSnapshotWithSummary(const TaskSnapshot &task, const QString &summary)
{
    TaskSnapshot copy = cloneTaskSnapshot(task);
    const KCalendarCore::Todo::Ptr todo = cloneTodo(copy.todo);
    if (!todo.isNull())
    {
        todo->setSummary(summary);
        copy.todo = todoSnapshot(todo);
    }
    return copy;
}

QList<TaskSnapshot> cloneTaskSnapshots(const QList<TaskSnapshot> &tasks)
{
    QList<TaskSnapshot> copies;
    copies.reserve(tasks.size());
    for (const TaskSnapshot &task : tasks)
    {
        copies.append(cloneTaskSnapshot(task));
    }
    return copies;
}

} // namespace CalendarSnapshot
