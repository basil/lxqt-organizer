#ifndef VDIR_H
#define VDIR_H

#include "storageoperationresult.h"

#include <QHash>
#include <QList>
#include <QMutex>
#include <QString>

#include <variant>

class QFileInfo;

// @thread Single-threaded per instance: all calls must come from the path's
// VdirIoScheduler worker. The leaf cache mutexes protect cache integrity at the
// worker/watcher boundary; they do not authorize concurrent method calls.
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

    Vdir(const QString &path, const QString &extension, const QString &displayName, const QString &color);

    StorageStatus ensure();
    StorageStatus ensureDirectory();
    StorageStatus ensureMetadata();
    QString path() const;
    QString displayName() const;
    QString color() const;
    QString readMetadata(const QString &name) const;
    StorageStatus writeMetadata(const QString &name, const QString &value) const;
    QList<ItemState> itemStates() const;
    QString hrefForUid(const QString &uid) const;
    // No advisory .lock files: common vdir peers do not participate, so
    // interoperability relies on atomic writes plus etag preconditions.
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
    struct CachedItemStates
    {
        qint64 directoryLastModifiedMsecs = -1;
        QList<ItemState> states;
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
    void forgetItemStates() const;
    void forgetItemCaches(const QString &href) const;

    QString m_path;
    QString m_extension;
    QString m_displayName;
    QString m_color;
    // Leaf cache mutex: must not call out while held. Const read/write methods
    // update the etag cache so repositories can be reused across worker calls.
    mutable QHash<QString, CachedEtag> m_etagCache;
    mutable QMutex m_etagCacheMutex;
    mutable CachedItemStates m_itemStatesCache;
    // Leaf cache mutex: must not call out while held.
    mutable QMutex m_itemStatesCacheMutex;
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
