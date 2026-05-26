#include "collectionhealthservice.h"

#include "contactrepository.h"
#include "calendarobjectrepository.h"
#include "collectioncatalog.h"
#include "vdirioscheduler.h"

#include <QHash>
#include <QStringList>

CollectionHealthService::CollectionHealthService(const CollectionCatalog &catalog, const VdirIoScheduler &vdirIo)
    : m_catalog(catalog)
    , m_vdirIo(vdirIo)
{}

QString CollectionHealthService::statusSummary() const
{
    QStringList status;
    const QString catalogStatus = m_catalog.statusSummary();
    if (!catalogStatus.isEmpty())
    {
        status.append(catalogStatus.split(QLatin1Char('\n'), Qt::SkipEmptyParts));
    }

    for (const Collection &collection : m_catalog.calendarList())
    {
        const CalendarObjectRepository repository(collection, m_vdirIo);
        if (!repository.isValid())
        {
            continue;
        }
        QHash<QString, int> skippedByStatus;
        for (const CalendarObjectRepository::ReadResult &readResult : repository.readObjects())
        {
            if (!readResult.isOk())
            {
                skippedByStatus[QString::fromLatin1(storageStatusName(readResult.status))] += 1;
            }
        }
        for (auto it = skippedByStatus.cbegin(); it != skippedByStatus.cend(); ++it)
        {
            status.append(QStringLiteral("Calendar collection '%1': %2 item(s) skipped (%3).")
                              .arg(collection.displayName)
                              .arg(it.value())
                              .arg(it.key()));
        }
    }

    for (const Collection &collection : m_catalog.addressBookList())
    {
        const ContactRepository repository(collection, m_vdirIo);
        if (!repository.isValid())
        {
            continue;
        }
        QHash<QString, int> skippedByStatus;
        QHash<QString, int> uidCounts;
        for (const ContactRepository::ReadResult &readResult : repository.readObjects())
        {
            if (!readResult.isOk())
            {
                skippedByStatus[QString::fromLatin1(storageStatusName(readResult.status))] += 1;
                continue;
            }
            const ContactSnapshot &contact = readResult.object;
            if (!contact.uid.isEmpty())
            {
                uidCounts[contact.uid] += 1;
            }
        }
        for (auto it = skippedByStatus.cbegin(); it != skippedByStatus.cend(); ++it)
        {
            status.append(QStringLiteral("Address book collection '%1': %2 item(s) skipped (%3).")
                              .arg(collection.displayName)
                              .arg(it.value())
                              .arg(it.key()));
        }
        int duplicateUids = 0;
        for (auto it = uidCounts.cbegin(); it != uidCounts.cend(); ++it)
        {
            if (it.value() > 1)
            {
                ++duplicateUids;
            }
        }
        if (duplicateUids > 0)
        {
            status.append(QStringLiteral("Address book collection '%1': %2 duplicate UID(s) detected.")
                              .arg(collection.displayName)
                              .arg(duplicateUids));
        }
    }

    return status.join(QLatin1Char('\n'));
}
