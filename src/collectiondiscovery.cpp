#include "collectiondiscovery.h"

#include "collectionutils.h"
#include "vdir.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>
#include <QStringList>

#include <algorithm>

namespace {

using CollectionUtils::defaultColor;
using CollectionUtils::directoryLooksLikeVdir;
using CollectionUtils::extensionForKind;
using CollectionUtils::normalizedHexColor;
using CollectionUtils::pathIdentity;

QString basenameForPath(const QString &path)
{
    const QString name = QFileInfo(path).fileName();
    return name.isEmpty() ? path : name;
}

bool parseOrderMetadata(const QString &value, int *order)
{
    const QString trimmed = value.trimmed();
    if (trimmed.isEmpty())
    {
        return false;
    }
    for (const QChar ch : trimmed)
    {
        if (ch < QLatin1Char('0') || ch > QLatin1Char('9'))
        {
            return false;
        }
    }

    bool ok = false;
    const int parsed = trimmed.toInt(&ok);
    if (!ok)
    {
        return false;
    }

    *order = parsed;
    return true;
}

} // namespace

QList<QString> CollectionDiscovery::discoverDirectories(const QString &path, CollectionKind kind) const
{
    const QString root = QDir::cleanPath(path);
    const QDir dir(root);
    if (root.isEmpty() || !dir.exists())
    {
        return {};
    }

    QList<QString> matches;
    const QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name);
    for (const QFileInfo &entry : entries)
    {
        const QString childPath = entry.absoluteFilePath();
        if (!directoryLooksLikeVdir(childPath, kind))
        {
            continue;
        }

        const QString identity = pathIdentity(childPath);
        if (!identity.isEmpty())
        {
            matches.append(identity);
        }
    }

    matches.removeDuplicates();
    std::sort(matches.begin(), matches.end());
    return matches;
}

QString CollectionDiscovery::concreteIdForPath(const QString &sourceId,
                                               const QString &path,
                                               const QHash<QString, Collection> &existing) const
{
    const QString identity = pathIdentity(path);
    const QByteArray digest = QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256).toHex();
    int hashLength = 12;
    while (hashLength <= digest.size())
    {
        const QString id = QStringLiteral("%1-%2").arg(sourceId, QString::fromLatin1(digest.left(hashLength)));
        if (!existing.contains(id))
        {
            return id;
        }
        ++hashLength;
    }
    const QString baseId = QStringLiteral("%1-%2").arg(sourceId, QString::fromLatin1(digest));
    int suffix = 2;
    while (true)
    {
        QString id = baseId;
        id += QLatin1Char('-');
        id += QString::number(suffix);
        if (!existing.contains(id))
        {
            return id;
        }
        ++suffix;
    }
}

Collection CollectionDiscovery::collectionFromSource(const CollectionSource &source,
                                                     const QString &id,
                                                     const QString &path,
                                                     bool discovered) const
{
    Collection collection;
    collection.id = id;
    collection.sourceId = source.id;
    collection.kind = source.kind;
    collection.path = QDir::cleanPath(path);
    collection.canonicalPath = pathIdentity(collection.path);
    collection.discovered = discovered;

    if (collection.canonicalPath.isEmpty())
    {
        collection.access = CollectionAccess::Invalid;
        collection.status = QStringLiteral("Collection path does not exist.");
        return collection;
    }

    const QString sourceColor = normalizedHexColor(source.color);
    Vdir metadata(collection.canonicalPath, extensionForKind(source.kind), source.displayName, sourceColor);
    const QString metadataName = metadata.readMetadata(QStringLiteral("displayname")).trimmed();
    const QString rawMetadataColor = metadata.readMetadata(QStringLiteral("color"));
    const QString metadataColor = normalizedHexColor(rawMetadataColor);
    const QString rawMetadataOrder = metadata.readMetadata(QStringLiteral("order"));
    QStringList status;
    if (!rawMetadataColor.trimmed().isEmpty() && metadataColor.isEmpty())
    {
        status.append(QStringLiteral("Invalid color metadata ignored."));
    }
    if (!rawMetadataOrder.trimmed().isEmpty())
    {
        int parsedOrder = 0;
        if (parseOrderMetadata(rawMetadataOrder, &parsedOrder))
        {
            collection.hasOrder = true;
            collection.order = parsedOrder;
        }
        else
        {
            status.append(QStringLiteral("Invalid order metadata ignored."));
        }
    }

    if (discovered)
    {
        collection.displayName = metadataName.isEmpty() ? source.displayName : metadataName;
    }
    else
    {
        collection.displayName = source.displayName.isEmpty() ? metadataName : source.displayName;
    }
    if (collection.displayName.isEmpty())
    {
        collection.displayName = basenameForPath(collection.canonicalPath);
    }
    if (discovered)
    {
        collection.color = metadataColor.isEmpty() ? sourceColor : metadataColor;
    }
    else
    {
        collection.color = sourceColor.isEmpty() ? metadataColor : sourceColor;
    }
    if (collection.color.isEmpty())
    {
        collection.color = defaultColor(source.kind);
    }
    collection.ignoreAlarms = source.kind == CollectionKind::Calendar && source.ignoreAlarms;
    const bool filesystemWritable = isWritableDirectory(collection.canonicalPath);
    collection.access =
        source.readOnly || !filesystemWritable ? CollectionAccess::ReadOnly : CollectionAccess::ReadWrite;
    if (source.readOnly)
    {
        status.append(QStringLiteral("Configured read-only."));
    }
    else if (!filesystemWritable)
    {
        status.append(QStringLiteral("Filesystem is not writable."));
    }
    collection.status = status.join(QLatin1Char(' '));
    return collection;
}

bool CollectionDiscovery::isWritableDirectory(const QString &path) const
{
    const QFileInfo info(path);
    return info.exists() && info.isDir() && info.isWritable() && QStorageInfo(path).isReady() &&
           !QStorageInfo(path).isReadOnly();
}
