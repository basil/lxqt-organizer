#include "collectioncatalog.h"

#include "collectionutils.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <limits>

namespace {

using CollectionUtils::kindName;

QString sourceTitle(const CollectionSource &source)
{
    return source.displayName.isEmpty() ? source.id : source.displayName;
}

QString basenameForPath(const QString &path)
{
    const QString name = QFileInfo(path).fileName();
    return name.isEmpty() ? path : name;
}

} // namespace

bool CollectionCatalog::load(CollectionCatalog *catalog)
{
    if (!catalog)
    {
        return false;
    }

    CollectionConfigStore::LoadedConfig config;
    const CollectionConfigStore configStore;
    const bool loaded = configStore.load(&config);

    const CollectionDiscovery discovery;
    *catalog = CollectionCatalog::fromConfig(config, discovery, loaded);
    return loaded;
}

CollectionCatalog CollectionCatalog::fromConfig(const CollectionConfigStore::LoadedConfig &config,
                                                const CollectionDiscovery &discovery,
                                                bool validateDefaultCollections)
{
    CollectionCatalog catalog;
    catalog.m_calendarSources = {};
    catalog.m_addressBookSources = {};
    catalog.m_defaultCalendarId = config.defaultCalendarId;
    catalog.m_defaultCalendarPath = config.defaultCalendarPath;
    catalog.m_defaultAddressBookId = config.defaultAddressBookId;
    catalog.m_defaultAddressBookPath = config.defaultAddressBookPath;
    catalog.m_status = config.status;

    for (const CollectionSource &source : config.calendarSources)
    {
        catalog.addSource(source, discovery);
    }
    for (const CollectionSource &source : config.addressBookSources)
    {
        catalog.addSource(source, discovery);
    }

    catalog.makeDisplayNamesUnique(&catalog.m_calendars);
    catalog.makeDisplayNamesUnique(&catalog.m_addressBooks);
    if (validateDefaultCollections)
    {
        catalog.validateDefaults();
    }
    return catalog;
}

const QHash<QString, Collection> &CollectionCatalog::calendars() const
{
    return m_calendars;
}

const QHash<QString, Collection> &CollectionCatalog::addressBooks() const
{
    return m_addressBooks;
}

QList<CollectionSource> CollectionCatalog::calendarSources() const
{
    return m_calendarSources;
}

QList<CollectionSource> CollectionCatalog::addressBookSources() const
{
    return m_addressBookSources;
}

QList<Collection> CollectionCatalog::calendarList() const
{
    QList<Collection> list;
    for (const QString &id : m_calendarOrder)
    {
        auto it = m_calendars.constFind(id);
        if (it != m_calendars.constEnd())
        {
            list.append(it.value());
        }
    }
    return list;
}

QList<Collection> CollectionCatalog::addressBookList() const
{
    QList<Collection> list;
    for (const QString &id : m_addressBookOrder)
    {
        auto it = m_addressBooks.constFind(id);
        if (it != m_addressBooks.constEnd())
        {
            list.append(it.value());
        }
    }
    return list;
}

QString CollectionCatalog::defaultCalendarId() const
{
    return m_defaultCalendarId;
}

QString CollectionCatalog::defaultCalendarPath() const
{
    return m_defaultCalendarPath;
}

QString CollectionCatalog::defaultAddressBookId() const
{
    return m_defaultAddressBookId;
}

QString CollectionCatalog::defaultAddressBookPath() const
{
    return m_defaultAddressBookPath;
}

QString CollectionCatalog::statusSummary() const
{
    return m_status.join(QLatin1Char('\n'));
}

std::optional<Collection> CollectionCatalog::calendar(const QString &id) const
{
    auto it = m_calendars.constFind(id);
    return it == m_calendars.constEnd() ? std::nullopt : std::optional<Collection>(it.value());
}

std::optional<Collection> CollectionCatalog::addressBook(const QString &id) const
{
    auto it = m_addressBooks.constFind(id);
    return it == m_addressBooks.constEnd() ? std::nullopt : std::optional<Collection>(it.value());
}

std::optional<Collection> CollectionCatalog::defaultCalendar() const
{
    return defaultCollection(CollectionKind::Calendar);
}

std::optional<Collection> CollectionCatalog::defaultAddressBook() const
{
    return defaultCollection(CollectionKind::AddressBook);
}

void CollectionCatalog::addSource(const CollectionSource &source, const CollectionDiscovery &discovery)
{
    if (source.kind == CollectionKind::Calendar)
    {
        m_calendarSources.append(source);
    }
    else
    {
        m_addressBookSources.append(source);
    }

    if (!source.status.isEmpty())
    {
        appendStatus(
            QStringLiteral("%1 source '%2': %3").arg(kindName(source.kind), sourceTitle(source), source.status));
    }
    if (!source.valid)
    {
        return;
    }

    if (source.type == CollectionSourceType::Vdir)
    {
        addExplicitCollection(source, discovery);
    }
    else
    {
        addDiscoveredCollections(source, discovery);
    }
}

void CollectionCatalog::addExplicitCollection(const CollectionSource &source, const CollectionDiscovery &discovery)
{
    const QHash<QString, Collection> &collections =
        source.kind == CollectionKind::Calendar ? m_calendars : m_addressBooks;
    const QString collectionId = discovery.concreteIdForPath(source.id, source.runtimePath, collections);
    Collection collection = discovery.collectionFromSource(source, collectionId, source.runtimePath, false);
    if (collection.isValid())
    {
        if (source.kind == CollectionKind::Calendar)
        {
            m_calendars.insert(collection.id, collection);
            m_calendarOrder.append(collection.id);
        }
        else
        {
            m_addressBooks.insert(collection.id, collection);
            m_addressBookOrder.append(collection.id);
        }
        if (!collection.status.isEmpty())
        {
            appendStatus(QStringLiteral("%1 collection '%2': %3")
                             .arg(kindName(source.kind), collection.displayName, collection.status));
        }
    }
    else
    {
        appendStatus(
            QStringLiteral("%1 source '%2': %3").arg(kindName(source.kind), sourceTitle(source), collection.status));
    }
}

void CollectionCatalog::addDiscoveredCollections(const CollectionSource &source, const CollectionDiscovery &discovery)
{
    const QList<QString> directories = discovery.discoverDirectories(source.runtimePath, source.kind);
    if (directories.isEmpty())
    {
        appendStatus(QStringLiteral("%1 source '%2': discover path matched no directories.")
                         .arg(kindName(source.kind), sourceTitle(source)));
        return;
    }

    QHash<QString, Collection> existing = source.kind == CollectionKind::Calendar ? m_calendars : m_addressBooks;
    QList<Collection> collections;
    for (const QString &path : directories)
    {
        if (hasCollectionPath(source.kind, path))
        {
            continue;
        }
        const QString id = discovery.concreteIdForPath(source.id, path, existing);
        Collection collection = discovery.collectionFromSource(source, id, path, true);
        if (collection.isValid())
        {
            existing.insert(collection.id, collection);
            collections.append(collection);
        }
    }

    std::stable_sort(collections.begin(), collections.end(), [](const Collection &left, const Collection &right) {
        const int leftOrder = left.hasOrder ? left.order : std::numeric_limits<int>::max();
        const int rightOrder = right.hasOrder ? right.order : std::numeric_limits<int>::max();
        if (leftOrder != rightOrder)
        {
            return leftOrder < rightOrder;
        }
        return left.canonicalPath < right.canonicalPath;
    });

    for (const Collection &collection : collections)
    {
        if (source.kind == CollectionKind::Calendar)
        {
            m_calendars.insert(collection.id, collection);
            m_calendarOrder.append(collection.id);
        }
        else
        {
            m_addressBooks.insert(collection.id, collection);
            m_addressBookOrder.append(collection.id);
        }
        if (!collection.status.isEmpty())
        {
            appendStatus(QStringLiteral("%1 collection '%2': %3")
                             .arg(kindName(source.kind), collection.displayName, collection.status));
        }
    }
}

std::optional<Collection> CollectionCatalog::defaultCollection(CollectionKind kind) const
{
    const QString defaultId = kind == CollectionKind::Calendar ? m_defaultCalendarId : m_defaultAddressBookId;
    const QString defaultPath = kind == CollectionKind::Calendar ? m_defaultCalendarPath : m_defaultAddressBookPath;
    const QHash<QString, Collection> &collections = kind == CollectionKind::Calendar ? m_calendars : m_addressBooks;

    if (defaultId.isEmpty())
    {
        return std::nullopt;
    }

    if (defaultPath.isEmpty())
    {
        auto it = collections.constFind(defaultId);
        if (it != collections.constEnd() && it.value().isWritable())
        {
            return it.value();
        }
        for (auto sourceIt = collections.constBegin(); sourceIt != collections.constEnd(); ++sourceIt)
        {
            if (sourceIt.value().sourceId == defaultId && sourceIt.value().isWritable())
            {
                return sourceIt.value();
            }
        }
        return std::nullopt;
    }

    for (auto it = collections.constBegin(); it != collections.constEnd(); ++it)
    {
        const Collection &collection = it.value();
        if (collection.sourceId == defaultId && collection.canonicalPath == defaultPath && collection.isWritable())
        {
            return collection;
        }
    }

    return std::nullopt;
}

bool CollectionCatalog::hasCollectionPath(CollectionKind kind, const QString &canonicalPath) const
{
    const QHash<QString, Collection> &collections = kind == CollectionKind::Calendar ? m_calendars : m_addressBooks;
    for (auto it = collections.constBegin(); it != collections.constEnd(); ++it)
    {
        if (it.value().canonicalPath == canonicalPath)
        {
            return true;
        }
    }
    return false;
}

void CollectionCatalog::makeDisplayNamesUnique(QHash<QString, Collection> *collections)
{
    QHash<QString, QList<QString>> originalsByName;
    for (auto it = collections->cbegin(); it != collections->cend(); ++it)
    {
        originalsByName[it.value().displayName.toCaseFolded()].append(it.key());
    }

    for (const QList<QString> &ids : originalsByName)
    {
        if (ids.size() < 2)
        {
            continue;
        }

        constexpr int maxDisambiguationDepth = 8;
        int depth = 1;
        bool unique = false;
        while (!unique && depth <= maxDisambiguationDepth)
        {
            QSet<QString> labels;
            unique = true;
            for (const QString &id : ids)
            {
                const Collection collection = collections->value(id);
                QStringList parts =
                    QDir::cleanPath(collection.canonicalPath).split(QLatin1Char('/'), Qt::SkipEmptyParts);
                const int start = std::max(0, static_cast<int>(parts.size()) - depth);
                const QString hint = parts.mid(start, depth).join(QLatin1Char('/'));
                const QString label = QStringLiteral("%1 (%2)").arg(collection.displayName, hint);
                const QString folded = label.toCaseFolded();
                if (labels.contains(folded))
                {
                    unique = false;
                    break;
                }
                labels.insert(folded);
            }
            if (!unique)
            {
                ++depth;
            }
        }
        const bool useIdFallback = !unique;

        for (const QString &id : ids)
        {
            Collection collection = collections->value(id);
            QString hint;
            if (useIdFallback)
            {
                hint = id;
            }
            else
            {
                QStringList parts =
                    QDir::cleanPath(collection.canonicalPath).split(QLatin1Char('/'), Qt::SkipEmptyParts);
                const int start = std::max(0, static_cast<int>(parts.size()) - depth);
                hint = parts.mid(start, depth).join(QLatin1Char('/'));
                if (hint.isEmpty())
                {
                    hint = basenameForPath(collection.canonicalPath);
                }
            }
            collection.displayName = QStringLiteral("%1 (%2)").arg(collection.displayName, hint);
            collections->insert(id, collection);
        }
    }
}

void CollectionCatalog::validateDefaults()
{
    auto validateKind = [this](CollectionKind kind) {
        const QString defaultId = kind == CollectionKind::Calendar ? m_defaultCalendarId : m_defaultAddressBookId;
        const QHash<QString, Collection> &collections = kind == CollectionKind::Calendar ? m_calendars : m_addressBooks;

        bool hasWritable = false;
        for (auto it = collections.cbegin(); it != collections.cend(); ++it)
        {
            hasWritable = hasWritable || it.value().isWritable();
        }
        if (!hasWritable)
        {
            appendStatus(QStringLiteral("No writable %1 collection is available.").arg(kindName(kind)));
        }
        if (!defaultId.isEmpty() && !defaultCollection(kind))
        {
            appendStatus(QStringLiteral("Configured default %1 collection is missing, read-only, or unavailable.")
                             .arg(kindName(kind)));
        }
    };

    validateKind(CollectionKind::Calendar);
    validateKind(CollectionKind::AddressBook);
}

void CollectionCatalog::appendStatus(const QString &message)
{
    if (!message.isEmpty())
    {
        m_status.append(message);
    }
}
