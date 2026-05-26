#ifndef TODOPATCHER_H
#define TODOPATCHER_H

#include "calendareditordata.h"

#include <QSharedPointer>

namespace KCalendarCore {
class Todo;
}

namespace TodoPatcher {

struct Options
{
    bool due = true;
    bool summary = true;
    bool description = true;
    bool priority = true;
    bool highlightMode = true;
    bool completed = true;
    bool rollForward = true;
    bool recurrence = false;
};

Options changedOptionsForTodo(const QSharedPointer<KCalendarCore::Todo> &todo, const TaskFields &patch);
bool hasChanges(const Options &options);
void applyToTodo(const QSharedPointer<KCalendarCore::Todo> &todo, const TaskFields &patch, Options options = {});

} // namespace TodoPatcher

#endif // TODOPATCHER_H
