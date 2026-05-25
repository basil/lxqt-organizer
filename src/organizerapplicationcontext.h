#ifndef ORGANIZERAPPLICATIONCONTEXT_H
#define ORGANIZERAPPLICATIONCONTEXT_H

#include "appointmentreader.h"
#include "appointmentservice.h"
#include "collectioncatalog.h"
#include "collectionservice.h"
#include "contactservice.h"
#include "taskservice.h"
#include "vdirchangemonitor.h"
#include "vdirioscheduler.h"

#include <QObject>
#include <QSet>

#include <atomic>
#include <memory>

// @thread GUI; owns QFileSystemWatcher-backed monitor and the vdir scheduler.
class OrganizerApplicationContext
{
public:
    OrganizerApplicationContext();
    OrganizerApplicationContext(const OrganizerApplicationContext &) = delete;
    OrganizerApplicationContext &operator=(const OrganizerApplicationContext &) = delete;
    OrganizerApplicationContext(OrganizerApplicationContext &&) = delete;
    OrganizerApplicationContext &operator=(OrganizerApplicationContext &&) = delete;

    bool loadCollections();
    bool reloadCollections();

    std::shared_ptr<const CollectionCatalog> catalog() const;
    std::shared_ptr<const CollectionCatalog> catalogSnapshot() const;
    const CollectionService &collectionService() const;
    const AppointmentReader &appointmentReader() const;
    const AppointmentService &appointmentService() const;
    const TaskService &taskService() const;
    const ContactService &contactService() const;
    const VdirChangeMonitor &vdirChangeMonitor() const;

private:
    void clearServiceCaches() const;
    void clearServiceCachesForVdirPaths(const QSet<QString> &paths) const;
    void syncServiceCachesForCatalogSwap(const CollectionCatalog &catalog) const;
    void rebuildVdirChangeMonitor();

    std::atomic<std::shared_ptr<const CollectionCatalog>> m_catalog;
    // Declaration order is load-bearing: repositories/services hold scheduler
    // references, so the scheduler must be constructed first and destroyed last.
    VdirIoScheduler m_vdirIoScheduler;
    CollectionService m_collectionService;
    AppointmentReader m_appointmentReader;
    AppointmentService m_appointmentService;
    TaskService m_taskService;
    ContactService m_contactService;
    QObject m_vdirChangeMonitorSink;
    VdirChangeMonitor m_vdirChangeMonitor;
};

#endif // ORGANIZERAPPLICATIONCONTEXT_H
