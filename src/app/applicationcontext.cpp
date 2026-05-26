#include "applicationcontext.h"

#include "eventreader.h"
#include "eventservice.h"
#include "collectioncatalog.h"
#include "collectionservice.h"
#include "contactservice.h"
#include "taskservice.h"
#include "vdirioscheduler.h"

#include <atomic>

class ApplicationContext::Impl
{
public:
    Impl();

    void clearServiceCaches() const;
    void syncServiceCachesForCatalogSwap(const CollectionCatalog &catalog) const;

    std::atomic<std::shared_ptr<const CollectionCatalog>> catalog;
    // Declaration order is load-bearing: repositories/services hold scheduler
    // references, so the scheduler must be constructed first and destroyed last.
    VdirIoScheduler vdirIoScheduler;
    CollectionService collectionService;
    EventReader eventReader;
    EventService eventService;
    TaskService taskService;
    ContactService contactService;
};

ApplicationContext::Impl::Impl()
    : catalog(std::make_shared<CollectionCatalog>())
    , collectionService([this]() { return catalog.load(); }, vdirIoScheduler)
    , eventReader(collectionService, vdirIoScheduler)
    , eventService(collectionService, vdirIoScheduler)
    , taskService(collectionService, vdirIoScheduler)
    , contactService(collectionService, vdirIoScheduler)
{
    eventService.setEventReader(&eventReader);
}

void ApplicationContext::Impl::clearServiceCaches() const
{
    eventReader.clearCache();
    eventService.clearCache();
    taskService.clearCache();
    contactService.clearCache();
}

void ApplicationContext::Impl::syncServiceCachesForCatalogSwap(const CollectionCatalog &catalog) const
{
    eventReader.clearCache();
    eventService.retainRepositoriesForCollections(catalog.calendarList());
    taskService.retainRepositoriesForCollections(catalog.calendarList());
    contactService.retainRepositoriesForCollections(catalog.addressBookList());
}

ApplicationContext::ApplicationContext()
    : m_impl(std::make_unique<Impl>())
{}

ApplicationContext::~ApplicationContext() = default;

bool ApplicationContext::loadCollections()
{
    CollectionCatalog catalog;
    const bool loaded = CollectionCatalog::load(&catalog);
    if (loaded)
    {
        auto newCatalog = std::make_shared<const CollectionCatalog>(std::move(catalog));
        syncServiceCachesForCatalogSwap(*newCatalog);
        m_impl->catalog.store(newCatalog);
    }
    return loaded;
}

bool ApplicationContext::reloadCollections()
{
    return loadCollections();
}

std::shared_ptr<const CollectionCatalog> ApplicationContext::catalog() const
{
    return catalogSnapshot();
}

std::shared_ptr<const CollectionCatalog> ApplicationContext::catalogSnapshot() const
{
    return m_impl->catalog.load();
}

const CollectionService &ApplicationContext::collectionService() const
{
    return m_impl->collectionService;
}

const EventReader &ApplicationContext::eventReader() const
{
    return m_impl->eventReader;
}

const EventService &ApplicationContext::eventService() const
{
    return m_impl->eventService;
}

const TaskService &ApplicationContext::taskService() const
{
    return m_impl->taskService;
}

const ContactService &ApplicationContext::contactService() const
{
    return m_impl->contactService;
}

void ApplicationContext::clearServiceCaches() const
{
    m_impl->clearServiceCaches();
}

void ApplicationContext::syncServiceCachesForCatalogSwap(const CollectionCatalog &catalog) const
{
    m_impl->syncServiceCachesForCatalogSwap(catalog);
}
