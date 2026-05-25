#include "vdiritemrepository.h"

#include "collectionutils.h"
#include "vdirioscheduler.h"

#include <QFileInfo>

#include <type_traits>
#include <utility>
#include <variant>

namespace {

VdirPath ioPathForCollection(const Collection &collection)
{
    return VdirPath::fromCanonicalPath(collection.canonicalPath.isEmpty() ? collection.path : collection.canonicalPath);
}

template <typename Callable>
auto runVdirIo(const Collection &collection,
               const VdirIoScheduler &scheduler,
               const QString &label,
               std::invoke_result_t<std::decay_t<Callable>> failureValue,
               Callable &&callable) -> std::invoke_result_t<std::decay_t<Callable>>
{
    const VdirPath path = ioPathForCollection(collection);
    return scheduler.runSync(path, label, std::move(failureValue), std::forward<Callable>(callable));
}

} // namespace

VdirItemRepository::VdirItemRepository(const Collection &collection, const VdirIoScheduler &vdirIo)
    : m_collection(collection)
    , m_vdirIo(vdirIo)
{
    if (!collection.canonicalPath.isEmpty())
    {
        m_vdir = std::make_unique<Vdir>(collection.canonicalPath,
                                        CollectionUtils::extensionForKind(collection.kind),
                                        collection.displayName,
                                        collection.color);
    }
}

const Collection &VdirItemRepository::collection() const
{
    return m_collection;
}

CollectionSummary VdirItemRepository::collectionSummary(bool ignoresAlarms) const
{
    return {m_collection.id, m_collection.displayName, m_collection.color, ignoresAlarms};
}

bool VdirItemRepository::isValid() const
{
    return m_vdir != nullptr;
}

StorageStatus VdirItemRepository::writeMetadata(const QString &name, const QString &value) const
{
    return runVdirIo(m_collection, m_vdirIo, QStringLiteral("metadata write"), StorageStatus::IoError, [this, name, value] {
        return isValid() ? m_vdir->writeMetadata(name, value) : StorageStatus::IoError;
    });
}

QList<VdirItemRepository::ItemState> VdirItemRepository::itemStates() const
{
    return runVdirIo(m_collection, m_vdirIo, QStringLiteral("item states"), QList<ItemState>(), [this] {
        QList<ItemState> result;
        if (!isValid())
        {
            return result;
        }
        for (const Vdir::ItemState &state : m_vdir->itemStates())
        {
            result.append(ItemState{state.href, state.etag});
        }
        return result;
    });
}

StorageStatus
VdirItemRepository::checkCurrentItem(const QString &href, const QString &expectedEtag, StorageRef *storage) const
{
    const ReadItemResult result = readCurrentItem(href, expectedEtag);
    if (storage)
    {
        *storage = result.storage;
    }
    return result.status;
}

VdirItemRepository::ReadItemResult VdirItemRepository::readCurrentItem(const QString &href,
                                                                       const QString &expectedEtag) const
{
    ReadItemResult result;
    result.storage = StorageRef{m_collection.id, href, expectedEtag};

    if (href.isEmpty() || expectedEtag.isEmpty())
    {
        result.status = StorageStatus::Unsupported;
        return result;
    }

    if (!isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }

    const Vdir::ReadItemResult current =
        runVdirIo(m_collection,
                  m_vdirIo,
                  QStringLiteral("item read"),
                  Vdir::ReadItemResult(StorageStatus::IoError),
                  [this, href] { return m_vdir->readItemWithEtag(href); });
    if (std::holds_alternative<StorageStatus>(current))
    {
        result.status = std::get<StorageStatus>(current);
        return result;
    }

    result.item = std::get<Vdir::ReadItem>(current);
    if (!result.item.isValid())
    {
        result.status = StorageStatus::IoError;
        return result;
    }
    if (result.item.etag != expectedEtag)
    {
        result.status = StorageStatus::Conflict;
        return result;
    }

    result.storage = StorageRef{m_collection.id, href, result.item.etag};
    result.status = StorageStatus::Ok;
    return result;
}

StorageStatus VdirItemRepository::remove(const StorageRef &storage) const
{
    if (storage.href.isEmpty())
    {
        return StorageStatus::Unsupported;
    }
    if (storage.etag.isEmpty())
    {
        return StorageStatus::Conflict;
    }
    return remove(storage.href, storage.etag);
}

QString VdirItemRepository::hrefForUid(const QString &uid) const
{
    return isValid() ? m_vdir->hrefForUid(uid) : QString();
}

StorageStatus VdirItemRepository::create(const QString &href, const QString &text, QString *etag) const
{
    return runVdirIo(m_collection, m_vdirIo, QStringLiteral("item create"), StorageStatus::IoError, [this, href, text, etag] {
        return isValid() ? m_vdir->createItem(href, text, etag) : StorageStatus::IoError;
    });
}

StorageStatus VdirItemRepository::replace(const QString &href,
                                          const QString &text,
                                          const QString &expectedEtag,
                                          QString *newEtag) const
{
    if (expectedEtag.isEmpty())
    {
        return StorageStatus::Conflict;
    }
    return runVdirIo(m_collection,
                     m_vdirIo,
                     QStringLiteral("item update"),
                     StorageStatus::IoError,
                     [this, href, text, expectedEtag, newEtag] {
                         return isValid() ? m_vdir->updateItem(href, text, expectedEtag, newEtag)
                                          : StorageStatus::IoError;
                     });
}

StorageStatus VdirItemRepository::remove(const QString &href, const QString &expectedEtag) const
{
    if (expectedEtag.isEmpty())
    {
        return StorageStatus::Conflict;
    }
    return runVdirIo(m_collection, m_vdirIo, QStringLiteral("item remove"), StorageStatus::IoError, [this, href, expectedEtag] {
        return isValid() ? m_vdir->removeItem(href, expectedEtag) : StorageStatus::IoError;
    });
}
