#ifndef IACTIVEPANE_H
#define IACTIVEPANE_H

#include "collectiontypes.h"

#include <QString>

class IActivePane
{
public:
    enum class Capability
    {
        Delete,
        Edit,
        Find,
        FindNext,
        FindPrev
    };

    virtual ~IActivePane() = default;
    virtual QString displayName() const = 0;
    virtual CollectionKind collectionKind() const = 0;

    virtual bool can(Capability capability) const = 0;
    virtual void invoke(Capability capability) = 0;

    virtual QString selectionStatusText() const = 0;
    virtual int visibleItemCount() const = 0;
};

#endif // IACTIVEPANE_H
