#ifndef WINDOWCONTEXT_H
#define WINDOWCONTEXT_H

#include "collectiontypes.h"
#include "contactsnapshot.h"

#include <QDate>
#include <QLocale>
#include <QString>

class WindowContext
{
public:
    virtual ~WindowContext() = default;

    virtual QLocale currentLocale() const = 0;
    virtual CollectionSummary collectionSummary(CollectionKind kind, const QString &collectionId) const = 0;
    virtual bool contactCollectionVisible(const QString &collectionId) const = 0;
    virtual QList<ContactSnapshot> visibleContacts() const = 0;
    virtual QDate selectedDate() const = 0;
    virtual void calendarDataChanged() = 0;
    virtual void contactsDataChanged() = 0;
};

#endif // WINDOWCONTEXT_H
