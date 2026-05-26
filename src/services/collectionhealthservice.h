#ifndef COLLECTIONHEALTHSERVICE_H
#define COLLECTIONHEALTHSERVICE_H

#include <QString>

class CollectionCatalog;
class VdirIoScheduler;

// @thread any-thread; uses the process-wide vdir scheduler for repository health reads.
class CollectionHealthService
{
public:
    CollectionHealthService(const CollectionCatalog &catalog, const VdirIoScheduler &vdirIo);

    QString statusSummary() const;

private:
    const CollectionCatalog &m_catalog;
    const VdirIoScheduler &m_vdirIo;
};

#endif // COLLECTIONHEALTHSERVICE_H
