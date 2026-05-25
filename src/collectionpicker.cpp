#include "collectionpicker.h"

#include <QHash>
#include <QInputDialog>
#include <QMessageBox>
#include <QStringList>

namespace {

QString collectionLabel(const Collection &collection, bool needsDisambiguation)
{
    if (!needsDisambiguation)
    {
        return collection.displayName;
    }
    return QStringLiteral("%1 (%2)").arg(collection.displayName, collection.canonicalPath);
}

} // namespace

namespace CollectionPicker {

CollectionSelection writableCollectionSelection(const CollectionCatalog &catalog,
                                                CollectionKind kind,
                                                const QString &selectedSidePanelKey,
                                                const QString &currentCollectionId,
                                                bool preferSelectedCollection)
{
    CollectionSelection selection;

    const QList<Collection> collections =
        kind == CollectionKind::Calendar ? catalog.calendarList() : catalog.addressBookList();
    QHash<QString, int> labelCounts;
    for (const Collection &collection : collections)
    {
        if (!collection.isWritable())
        {
            continue;
        }
        selection.collections.append(collection);
        labelCounts[collection.displayName] = labelCounts.value(collection.displayName) + 1;
    }

    const QString defaultId =
        kind == CollectionKind::Calendar ? catalog.defaultCalendarId() : catalog.defaultAddressBookId();
    const QString defaultPath =
        kind == CollectionKind::Calendar ? catalog.defaultCalendarPath() : catalog.defaultAddressBookPath();
    selection.hasConfiguredDefault = !defaultId.isEmpty();
    for (const Collection &collection : selection.collections)
    {
        if ((defaultPath.isEmpty() && collection.id == defaultId) ||
            (!defaultPath.isEmpty() && collection.sourceId == defaultId && collection.canonicalPath == defaultPath))
        {
            selection.defaultCollectionId = collection.id;
            break;
        }
    }

    QString currentSelectionId = selection.defaultCollectionId;
    const QString selectedCollectionPrefix = kind == CollectionKind::Calendar ? QStringLiteral("calendars:collection:")
                                                                              : QStringLiteral("contacts:collection:");
    if (!currentCollectionId.isEmpty())
    {
        for (const Collection &collection : selection.collections)
        {
            if (collection.id == currentCollectionId)
            {
                currentSelectionId = collection.id;
                break;
            }
        }
    }
    else if (preferSelectedCollection && selectedSidePanelKey.startsWith(selectedCollectionPrefix))
    {
        const QString selectedCollectionId = selectedSidePanelKey.mid(selectedCollectionPrefix.size());
        for (const Collection &collection : selection.collections)
        {
            if (collection.id == selectedCollectionId)
            {
                currentSelectionId = collection.id;
                break;
            }
        }
    }

    for (const Collection &collection : selection.collections)
    {
        const QString label = collectionLabel(collection, labelCounts.value(collection.displayName) > 1);
        if (!currentSelectionId.isEmpty() && collection.id == currentSelectionId)
        {
            selection.currentIndex = selection.options.size();
        }
        selection.options.append(qMakePair(label, collection.id));
    }
    return selection;
}

QString chooseWritableCollection(QWidget *parent,
                                 const CollectionSelection &selection,
                                 CollectionKind kind,
                                 const QString &purpose,
                                 const QString &title,
                                 const QString &noWritableCalendarMessage,
                                 const QString &noWritableAddressBookMessage,
                                 bool *ok)
{
    if (ok)
    {
        *ok = false;
    }
    if (selection.collections.isEmpty())
    {
        QMessageBox::warning(
            parent, title, kind == CollectionKind::Calendar ? noWritableCalendarMessage : noWritableAddressBookMessage);
        return QString();
    }

    if (selection.collections.size() == 1 &&
        (!selection.hasConfiguredDefault || !selection.defaultCollectionId.isEmpty()))
    {
        if (ok)
        {
            *ok = true;
        }
        return selection.collections.first().id;
    }

    QStringList labels;
    for (const QPair<QString, QString> &option : selection.options)
    {
        labels.append(option.first);
    }

    bool selected = false;
    const QString label =
        QInputDialog::getItem(parent, title, purpose, labels, selection.currentIndex, false, &selected);
    if (!selected || label.isEmpty())
    {
        return QString();
    }
    if (ok)
    {
        *ok = true;
    }
    const int selectedIndex = labels.indexOf(label);
    return selectedIndex >= 0 ? selection.options.at(selectedIndex).second : QString();
}

} // namespace CollectionPicker
