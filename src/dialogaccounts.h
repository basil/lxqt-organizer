#ifndef DIALOGACCOUNTS_H
#define DIALOGACCOUNTS_H

#include <QDialog>

#include "collectiontypes.h"

class CollectionCatalog;
class CollectionSourcePage;

namespace Ui {
class DialogAccounts;
}

class DialogAccounts : public QDialog
{
    Q_OBJECT

public:
    explicit DialogAccounts(QWidget *parent = nullptr, const CollectionCatalog *registry = nullptr);
    ~DialogAccounts() override;
    bool collectionsApplied() const;

private Q_SLOTS:
    void accept() override;
    void apply();

private:
    void setupCollectionsPage(const CollectionCatalog *registry);
    void connectCollectionPage(CollectionKind kind, CollectionSourcePage *page);
    void refreshDefaultSelector(CollectionKind kind);
    void addSource(CollectionKind kind);
    void editSelectedSource(CollectionKind kind);
    void removeSelectedSource(CollectionKind kind);
    void moveSelectedSource(CollectionKind kind, int delta);
    bool applyChanges();
    void setCollectionsChanged(bool changed);
    void sourceConfigurationChanged(CollectionKind kind);
    void reloadCollectionsFromRegistry(bool updateSources);
    void selectDefaultKey(CollectionKind kind);
    bool editSourceDialog(CollectionKind kind, CollectionSource *source, bool adding);
    bool validateSources(const QList<CollectionSource> &sources, QString *error) const;
    const QList<Collection> &collectionsForKind(CollectionKind kind) const;
    const QList<CollectionSource> &sourcesForKind(CollectionKind kind) const;
    QString configuredDefaultKeyForKind(CollectionKind kind) const;
    QString selectedDefaultKeyForKind(CollectionKind kind) const;
    CollectionSourcePage *pageForKind(CollectionKind kind) const;

    Ui::DialogAccounts *ui = nullptr;
    const CollectionCatalog *m_registry = nullptr;
    CollectionSourcePage *m_calendarPage = nullptr;
    CollectionSourcePage *m_addressBookPage = nullptr;
    QList<Collection> m_calendarCollections;
    QList<Collection> m_addressBookCollections;
    QString m_defaultCalendarId;
    QString m_defaultCalendarPath;
    QString m_defaultAddressBookId;
    QString m_defaultAddressBookPath;
    bool m_collectionsChanged = false;
    bool m_collectionsApplied = false;
};

#endif // DIALOGACCOUNTS_H
