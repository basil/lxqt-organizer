#include "organizerapplicationcontext.h"

#include <QDir>
#include <QFileInfo>
#include <QThread>

namespace {

QString normalizedPath(const QString &path)
{
    if (path.isEmpty())
    {
        return QString();
    }

    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    if (!canonical.isEmpty())
    {
        return QDir::cleanPath(canonical);
    }
    return QDir::cleanPath(info.absoluteFilePath());
}

} // namespace

OrganizerApplicationContext::OrganizerApplicationContext()
    : m_catalog(std::make_shared<CollectionCatalog>())
    , m_collectionService([this]() { return catalogSnapshot(); }, m_vdirIoScheduler)
    , m_appointmentReader(m_collectionService, m_vdirIoScheduler)
    , m_appointmentService(m_collectionService, m_vdirIoScheduler)
    , m_taskService(m_collectionService, m_vdirIoScheduler)
    , m_contactService(m_collectionService, m_vdirIoScheduler)
{
    QObject::connect(&m_vdirChangeMonitor,
                     &VdirChangeMonitor::pathsChanged,
                     &m_vdirChangeMonitorSink,
                     [this](const QSet<QString> &paths) { clearServiceCachesForVdirPaths(paths); },
                     Qt::QueuedConnection);
}

bool OrganizerApplicationContext::loadCollections()
{
    Q_ASSERT(m_vdirChangeMonitor.thread() == QThread::currentThread());

    CollectionCatalog catalog;
    const bool loaded = CollectionCatalog::load(&catalog);
    if (loaded)
    {
        auto newCatalog = std::make_shared<const CollectionCatalog>(std::move(catalog));
        m_catalog.store(newCatalog);
        syncServiceCachesForCatalogSwap(*newCatalog);
        rebuildVdirChangeMonitor();
    }
    return loaded;
}

bool OrganizerApplicationContext::reloadCollections()
{
    Q_ASSERT(m_vdirChangeMonitor.thread() == QThread::currentThread());
    return loadCollections();
}

std::shared_ptr<const CollectionCatalog> OrganizerApplicationContext::catalog() const
{
    return catalogSnapshot();
}

std::shared_ptr<const CollectionCatalog> OrganizerApplicationContext::catalogSnapshot() const
{
    return m_catalog.load();
}

const CollectionService &OrganizerApplicationContext::collectionService() const
{
    return m_collectionService;
}

const AppointmentReader &OrganizerApplicationContext::appointmentReader() const
{
    return m_appointmentReader;
}

const AppointmentService &OrganizerApplicationContext::appointmentService() const
{
    return m_appointmentService;
}

const TaskService &OrganizerApplicationContext::taskService() const
{
    return m_taskService;
}

const ContactService &OrganizerApplicationContext::contactService() const
{
    return m_contactService;
}

const VdirChangeMonitor &OrganizerApplicationContext::vdirChangeMonitor() const
{
    return m_vdirChangeMonitor;
}

void OrganizerApplicationContext::clearServiceCaches() const
{
    m_appointmentReader.clearCache();
    m_appointmentService.clearCache();
    m_taskService.clearCache();
    m_contactService.clearCache();
}

void OrganizerApplicationContext::clearServiceCachesForVdirPaths(const QSet<QString> &paths) const
{
    if (paths.isEmpty())
    {
        clearServiceCaches();
        return;
    }

    QSet<QString> normalizedPaths;
    for (const QString &path : paths)
    {
        const QString normalized = normalizedPath(path);
        if (!normalized.isEmpty())
        {
            normalizedPaths.insert(normalized);
        }
    }
    if (normalizedPaths.isEmpty())
    {
        clearServiceCaches();
        return;
    }

    QSet<QString> calendarIds;
    QSet<QString> addressBookIds;
    const std::shared_ptr<const CollectionCatalog> currentCatalog = catalogSnapshot();
    for (const Collection &collection : currentCatalog->calendarList())
    {
        if (normalizedPaths.contains(normalizedPath(collection.canonicalPath)))
        {
            calendarIds.insert(collection.id);
        }
    }
    for (const Collection &collection : currentCatalog->addressBookList())
    {
        if (normalizedPaths.contains(normalizedPath(collection.canonicalPath)))
        {
            addressBookIds.insert(collection.id);
        }
    }

    if (calendarIds.isEmpty() && addressBookIds.isEmpty())
    {
        clearServiceCaches();
        return;
    }

    m_appointmentReader.clearCacheForCollections(calendarIds);
    m_appointmentService.clearCacheForCollections(calendarIds);
    m_taskService.clearCacheForCollections(calendarIds);
    m_contactService.clearCacheForCollections(addressBookIds);
}

void OrganizerApplicationContext::syncServiceCachesForCatalogSwap(const CollectionCatalog &catalog) const
{
    m_appointmentReader.clearCache();
    m_appointmentService.retainRepositoriesForCollections(catalog.calendarList());
    m_taskService.retainRepositoriesForCollections(catalog.calendarList());
    m_contactService.retainRepositoriesForCollections(catalog.addressBookList());
}

void OrganizerApplicationContext::rebuildVdirChangeMonitor()
{
    Q_ASSERT(m_vdirChangeMonitor.thread() == QThread::currentThread());

    QStringList paths;
    const std::shared_ptr<const CollectionCatalog> currentCatalog = catalogSnapshot();
    for (const Collection &collection : currentCatalog->calendarList())
    {
        if (!collection.canonicalPath.isEmpty())
        {
            paths.append(collection.canonicalPath);
        }
    }
    for (const Collection &collection : currentCatalog->addressBookList())
    {
        if (!collection.canonicalPath.isEmpty())
        {
            paths.append(collection.canonicalPath);
        }
    }
    paths.removeDuplicates();
    m_vdirChangeMonitor.setWatchedPaths(paths);
}
