#ifndef COLLECTIONCATALOG_H
#define COLLECTIONCATALOG_H

#include "collectionconfigstore.h"
#include "collectiondiscovery.h"
#include "collectiontypes.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

class CollectionCatalog
{
public:
    static bool load(CollectionCatalog *catalog);
    static CollectionCatalog fromConfig(const CollectionConfigStore::LoadedConfig &config,
                                        const CollectionDiscovery &discovery,
                                        bool validateDefaultCollections = true);

    const QHash<QString, Collection> &calendars() const;
    const QHash<QString, Collection> &addressBooks() const;
    QList<CollectionSource> calendarSources() const;
    QList<CollectionSource> addressBookSources() const;
    QList<Collection> calendarList() const;
    QList<Collection> addressBookList() const;

    QString defaultCalendarId() const;
    QString defaultCalendarPath() const;
    QString defaultAddressBookId() const;
    QString defaultAddressBookPath() const;
    QString statusSummary() const;

    std::optional<Collection> calendar(const QString &id) const;
    std::optional<Collection> addressBook(const QString &id) const;
    std::optional<Collection> defaultCalendar() const;
    std::optional<Collection> defaultAddressBook() const;

private:
    void addSource(const CollectionSource &source, const CollectionDiscovery &discovery);
    void addExplicitCollection(const CollectionSource &source, const CollectionDiscovery &discovery);
    void addDiscoveredCollections(const CollectionSource &source, const CollectionDiscovery &discovery);
    std::optional<Collection> defaultCollection(CollectionKind kind) const;
    bool hasCollectionPath(CollectionKind kind, const QString &canonicalPath) const;
    void makeDisplayNamesUnique(QHash<QString, Collection> *collections);
    void validateDefaults();
    void appendStatus(const QString &message);

    QList<CollectionSource> m_calendarSources;
    QList<CollectionSource> m_addressBookSources;
    QHash<QString, Collection> m_calendars;
    QHash<QString, Collection> m_addressBooks;
    QStringList m_calendarOrder;
    QStringList m_addressBookOrder;
    QString m_defaultCalendarId;
    QString m_defaultCalendarPath;
    QString m_defaultAddressBookId;
    QString m_defaultAddressBookPath;
    QStringList m_status;
};

#endif // COLLECTIONCATALOG_H
