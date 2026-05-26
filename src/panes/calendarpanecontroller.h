#ifndef CALENDARPANECONTROLLER_H
#define CALENDARPANECONTROLLER_H

#include "calendarpane.h"

#include <QObject>

struct CollectionSelection;

class CalendarPaneController : public QObject
{
    Q_OBJECT

public:
    explicit CalendarPaneController(CalendarPane *pane, const CalendarPane::Deps &deps, QObject *parent = nullptr);

private:
    void newEvent(const QTime &initialStartTime, const QTime &initialEndTime);
    void updateEvent(const EventOccurrence &selectedEvent);
    void rescheduleEvent(const EventOccurrence &currentEvent,
                               const QTime &startTime,
                               const QTime &endTime);
    void quickAddTask(const QString &title);
    void newTask();
    void editTask(const TaskSnapshot &task);
    void deleteTaskWithPrompt(const TaskSnapshot &task);
    void deleteEventWithPrompt(const EventOccurrence &event);
    void setEventCompleted(const EventOccurrence &event, bool completed);
    void saveTaskInlineEdit(int row, const TaskSnapshot &task);
    bool editTaskInDialog(TaskSnapshot *task,
                          const QString &windowTitle,
                          const QList<QPair<QString, QString>> &collectionOptions,
                          int currentCollectionIndex,
                          QString *collectionId);
    CollectionSelection writableCalendarCollectionSelection(const QString &currentCollectionId = QString()) const;
    void reloadCalendar();
    void warnNoWritableCalendar() const;
    void warnReadOnlyCalendar() const;

    CalendarPane *m_pane = nullptr;
    CalendarPane::Deps m_deps;
};

#endif // CALENDARPANECONTROLLER_H
