#ifndef COLLECTIONHEALTHSERVICE_H
#define COLLECTIONHEALTHSERVICE_H

#include "vdirioscheduler.h"

#include <QString>

class CollectionCatalog;

// @thread any-thread; owns a scheduler for repository health reads.
class CollectionHealthService
{
public:
    explicit CollectionHealthService(const CollectionCatalog &catalog);

    QString statusSummary() const;

private:
    const CollectionCatalog &m_catalog;
    VdirIoScheduler m_vdirIoScheduler;
};

#endif // COLLECTIONHEALTHSERVICE_H
