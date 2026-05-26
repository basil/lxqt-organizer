#ifndef VDIR_H
#define VDIR_H

#include "storageresult.h"

#include <QHash>
#include <QList>
#include <QMutex>
#include <QString>

#include <variant>

class QFileInfo;

// @thread Thread-compatible, with normal application access serialized by the
// path's VdirIoScheduler worker. Standalone callers may use Vdir without a
// scheduler, but must not issue concurrent filesystem operations on the same
// instance. The leaf cache mutexes protect mutable const-method caches and
// targeted invalidation; they do not serialize complete vdir operations.
class Vdir
{
public:
    struct ItemState
    {
        QString href;
        QString etag;
    };

    struct ReadItem
    {
        QString content;
        QString etag;
        bool isValid() const { return !etag.isEmpty(); }
    };
    using ReadItemResult = std::variant<ReadItem, StorageStatus>;

    Vdir(const QString &path, const QString &extension);

    StorageStatus ensure();
    StorageStatus ensureDirectory();
    QString path() const;
    QString readMetadata(const QString &name) const;
    StorageStatus writeMetadata(const QString &name, const QString &value) const;
    QList<ItemState> itemStates() const;
    QString hrefForUid(const QString &uid) const;
    StorageStatus createItem(const QString &href, const QString &text, QString *etag = nullptr) const;
    StorageStatus
    updateItem(const QString &href, const QString &text, const QString &etag, QString *newEtag = nullptr) const;
    ReadItemResult readItemWithEtag(const QString &href) const;
    StorageStatus removeItem(const QString &href, const QString &etag) const;

    static bool isSafeHref(const QString &href, const QString &extension = QString());
    static bool isSafeMetadataName(const QString &name);
    static QString randomUid();

private:
    struct CachedEtag
    {
        qint64 size = -1;
        qint64 lastModifiedMsecs = -1;
        QString etag;
    };
    struct EtagReadResult
    {
        QString etag;
        StorageStatus status = StorageStatus::IoError;

        bool isOk() const { return status == StorageStatus::Ok && !etag.isEmpty(); }
    };

    QString pathForHref(const QString &href) const;
    bool hasCaseInsensitiveHrefCollision(const QString &href) const;
    template <typename Callable> StorageStatus mutateItem(const QString &href, Callable &&callable) const;
    QString etagForHref(const QString &href) const;
    EtagReadResult etagForHrefResult(const QString &href) const;
    QString etagForFile(const QString &href, const QFileInfo &file) const;
    EtagReadResult etagForFileResult(const QString &href, const QFileInfo &file) const;
    void rememberEtag(const QString &href, const QFileInfo &file, const QString &etag) const;
    void rememberEtagLocked(const QString &href, const QFileInfo &file, const QString &etag) const;
    void forgetEtag(const QString &href) const;
    void forgetEtagLocked(const QString &href) const;
    void forgetItemCaches(const QString &href) const;

    QString m_path;
    QString m_extension;
    // Leaf cache mutex: must not call out while held. Const read/write methods
    // update the etag cache so repositories can be reused across worker calls.
    mutable QHash<QString, CachedEtag> m_etagCache;
    mutable QMutex m_etagCacheMutex;
};

template <typename Callable> StorageStatus Vdir::mutateItem(const QString &href, Callable &&callable) const
{
    const QString path = pathForHref(href);
    if (path.isEmpty())
    {
        return StorageStatus::InvalidHref;
    }

    const StorageStatus status = callable(path);
    // Every item writer reaches this helper, so item-state and etag caches are
    // invalidated after successful writes and after failed cleanup paths.
    forgetItemCaches(href);
    return status;
}

#endif // VDIR_H
