#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <memory>

class EventReader;
class EventService;
class CollectionCatalog;
class CollectionService;
class ContactService;
class TaskService;

// @thread GUI; process/window-lifetime owner of CollectionCatalog snapshots,
// VdirIoScheduler, and all services/readers. MainWindow and panes receive
// references or non-owning pointers to these objects; they must not delete or
// retain them beyond the context lifetime.
class ApplicationContext
{
public:
    ApplicationContext();
    ~ApplicationContext();
    ApplicationContext(const ApplicationContext &) = delete;
    ApplicationContext &operator=(const ApplicationContext &) = delete;
    ApplicationContext(ApplicationContext &&) = delete;
    ApplicationContext &operator=(ApplicationContext &&) = delete;

    bool loadCollections();
    bool reloadCollections();

    std::shared_ptr<const CollectionCatalog> catalog() const;
    std::shared_ptr<const CollectionCatalog> catalogSnapshot() const;
    const CollectionService &collectionService() const;
    const EventReader &eventReader() const;
    const EventService &eventService() const;
    const TaskService &taskService() const;
    const ContactService &contactService() const;

private:
    void clearServiceCaches() const;
    void syncServiceCachesForCatalogSwap(const CollectionCatalog &catalog) const;

    class Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // APPLICATIONCONTEXT_H
