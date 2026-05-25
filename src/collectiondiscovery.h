#ifndef COLLECTIONDISCOVERY_H
#define COLLECTIONDISCOVERY_H

#include "collectiontypes.h"

#include <QHash>
#include <QList>
#include <QString>

class CollectionDiscovery
{
public:
    QList<QString> discoverDirectories(const QString &path, CollectionKind kind) const;
    QString
    concreteIdForPath(const QString &sourceId, const QString &path, const QHash<QString, Collection> &existing) const;
    Collection
    collectionFromSource(const CollectionSource &source, const QString &id, const QString &path, bool discovered) const;

private:
    bool isWritableDirectory(const QString &path) const;
};

#endif // COLLECTIONDISCOVERY_H
