#ifndef COLLECTIONPICKER_H
#define COLLECTIONPICKER_H

#include "collectioncatalog.h"
#include "collectiontypes.h"

#include <QList>
#include <QPair>
#include <QString>

class QWidget;

struct CollectionSelection
{
    QList<Collection> collections;
    QList<QPair<QString, QString>> options;
    int currentIndex = 0;
    QString defaultCollectionId;
    bool hasConfiguredDefault = false;
};

namespace CollectionPicker {

CollectionSelection writableCollectionSelection(const CollectionCatalog &catalog,
                                                CollectionKind kind,
                                                const QString &selectedSidePanelKey,
                                                const QString &currentCollectionId = QString(),
                                                bool preferSelectedCollection = true);
QString chooseWritableCollection(QWidget *parent,
                                 const CollectionSelection &selection,
                                 CollectionKind kind,
                                 const QString &purpose,
                                 const QString &title,
                                 const QString &noWritableCalendarMessage,
                                 const QString &noWritableAddressBookMessage,
                                 bool *ok);

} // namespace CollectionPicker

#endif // COLLECTIONPICKER_H
