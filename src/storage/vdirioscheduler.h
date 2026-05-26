#ifndef VDIRIOSCHEDULER_H
#define VDIRIOSCHEDULER_H

#include "storageresult.h"
#include "collectiontypes.h"
#include "storagelog.h"

#include <QFuture>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QPromise>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QtConcurrent/QtConcurrentRun>

#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

class VdirPath
{
public:
    static VdirPath fromCanonicalPath(const QString &path);
    static VdirPath fromCollection(const Collection &collection);

    bool isValid() const { return !m_path.isEmpty(); }
    QString path() const { return m_path; }

private:
    explicit VdirPath(QString path);

    QString m_path;
};

// @thread any-thread; public entry points are mutex-protected.
// Path-keyed storage scheduler for vdir repositories.
//
// The scheduler serializes work only inside this process. External writers such
// as vdirsyncer, khal, khard, or another organizer process are handled by vdir
// atomic file writes plus etag/conflict checks in the storage layer, not by this
// queue. Keep this class as vdir storage infrastructure; it is not a general app
// executor: callers must supply a VdirPath produced from canonical collection
// paths, not arbitrary work-queue keys.
//
// Scaling note: one idle worker thread per vdir is acceptable for the expected
// desktop case up to roughly 64 collections. If that stops holding, replace the
// worker map with a bounded thread pool plus a key->FIFO queue map so each vdir
// path still has in-order execution while independent paths share workers.
class VdirIoScheduler
{
public:
    VdirIoScheduler();
    ~VdirIoScheduler();

    VdirIoScheduler(const VdirIoScheduler &) = delete;
    VdirIoScheduler &operator=(const VdirIoScheduler &) = delete;

    // Queues callable on the worker for path. Invalid paths or submissions
    // after shutdown complete with the caller-provided failure value.
    template <typename Callable>
    auto submit(const VdirPath &path,
                const QString &label,
                std::invoke_result_t<std::decay_t<Callable>> failureValue,
                Callable &&callable) const -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>;

    template <typename Callable>
    auto submit(const VdirPath &path, const QString &label, Callable &&callable) const
        -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>;

    // Runs composite orchestration that may synchronously enter multiple vdir
    // workers. The orchestration callable is intentionally run outside the path
    // workers; every repository leaf operation it performs still reaches
    // runSync() and executes on that leaf path's own worker. This does not lock
    // all paths as a single multi-path transaction.
    //
    // Paths are normalized, sorted, and deduplicated before the orchestration is
    // queued. Invalid paths fail the submission; duplicate paths are logged and
    // collapsed so caller mistakes are visible but same-path composites still
    // run deterministically.
    template <typename Callable>
    auto submitComposite(const QList<VdirPath> &paths,
                         const QString &label,
                         std::invoke_result_t<std::decay_t<Callable>> failureValue,
                         Callable &&callable) const -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>;

    template <typename Callable>
    auto submitMultiPath(const QList<VdirPath> &paths,
                         const QString &label,
                         std::invoke_result_t<std::decay_t<Callable>> failureValue,
                         Callable &&callable) const -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>;

    // Synchronous adapter for repository APIs. If called from the path's worker,
    // the callable runs inline so higher-level operations can be scheduled on a
    // vdir worker without re-queueing their leaf repository calls.
    template <typename Callable>
    auto runSync(const VdirPath &path,
                 const QString &label,
                 std::invoke_result_t<std::decay_t<Callable>> failureValue,
                 Callable &&callable) const -> std::invoke_result_t<std::decay_t<Callable>>;

    void shutdown();
    bool isWorkerThread() const;
    bool isWorkerThreadForPath(const VdirPath &path) const;

private:
    friend class VdirPath;

    struct Worker;

    std::shared_ptr<Worker> workerForPath(const QString &path) const;
    static QString normalizedPath(const QString &path);
    static std::optional<QStringList> normalizedCompositePaths(const QList<VdirPath> &paths, const QString &label);

    mutable QMutex m_mutex;
    mutable QHash<QString, std::shared_ptr<Worker>> m_workers;
    mutable bool m_shuttingDown = false;
};

struct VdirIoScheduler::Worker
{
    QString path;
    QThread *thread = nullptr;
    QPointer<QObject> receiver;
    bool quitPosted = false;

    ~Worker();
    void requestQuit();
    void wait(unsigned long timeoutMsecs);
};

template <typename Callable>
auto VdirIoScheduler::submit(const VdirPath &path,
                             const QString &label,
                             std::invoke_result_t<std::decay_t<Callable>> failureValue,
                             Callable &&callable) const -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>
{
    using Result = std::invoke_result_t<std::decay_t<Callable>>;

    auto promise = std::make_shared<QPromise<Result>>();
    QFuture<Result> future = promise->future();
    promise->start();

    std::shared_ptr<Worker> worker = workerForPath(path.path());
    if (!worker || worker->receiver.isNull())
    {
        promise->addResult(std::move(failureValue));
        promise->finish();
        return future;
    }

    auto job = [promise, worker, callable = std::decay_t<Callable>(std::forward<Callable>(callable)), label]() mutable {
        qCDebug(storageLog) << "Running vdir IO job" << label << worker->path;
        Q_ASSERT(QThread::currentThread() == worker->thread);
        if constexpr (std::is_void_v<Result>)
        {
            callable();
            promise->finish();
        }
        else
        {
            promise->addResult(callable());
            promise->finish();
        }
    };

    QMetaObject::invokeMethod(worker->receiver, std::move(job), Qt::QueuedConnection);
    return future;
}

template <typename Callable>
auto VdirIoScheduler::submit(const VdirPath &path, const QString &label, Callable &&callable) const
    -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>
{
    static_assert(
        std::is_void_v<std::invoke_result_t<std::decay_t<Callable>>>,
        "non-void submit calls must provide an explicit failure value; pass failureValue as the third argument");
    using Result = std::invoke_result_t<std::decay_t<Callable>>;

    auto promise = std::make_shared<QPromise<Result>>();
    QFuture<Result> future = promise->future();
    promise->start();

    std::shared_ptr<Worker> worker = workerForPath(path.path());
    if (!worker || worker->receiver.isNull())
    {
        promise->finish();
        return future;
    }

    auto job = [promise, worker, callable = std::decay_t<Callable>(std::forward<Callable>(callable)), label]() mutable {
        qCDebug(storageLog) << "Running vdir IO job" << label << worker->path;
        Q_ASSERT(QThread::currentThread() == worker->thread);
        callable();
        promise->finish();
    };

    QMetaObject::invokeMethod(worker->receiver, std::move(job), Qt::QueuedConnection);
    return future;
}

template <typename Callable>
auto VdirIoScheduler::runSync(const VdirPath &path,
                              const QString &label,
                              std::invoke_result_t<std::decay_t<Callable>> failureValue,
                              Callable &&callable) const -> std::invoke_result_t<std::decay_t<Callable>>
{
    using Result = std::invoke_result_t<std::decay_t<Callable>>;

    const std::shared_ptr<Worker> worker = workerForPath(path.path());
    if (!worker || worker->receiver.isNull())
    {
        return failureValue;
    }

    if (QThread::currentThread() == worker->thread)
    {
        if constexpr (std::is_void_v<Result>)
        {
            std::forward<Callable>(callable)();
            return;
        }
        else
        {
            return std::forward<Callable>(callable)();
        }
    }

    {
        QMutexLocker locker(&m_mutex);
        for (auto it = m_workers.cbegin(); it != m_workers.cend(); ++it)
        {
            if (it.value() && it.value()->thread == QThread::currentThread())
            {
                Q_ASSERT_X(false,
                           "VdirIoScheduler::runSync",
                           "cross-vdir synchronous call from a different vdir worker can deadlock");
                return failureValue;
            }
        }
    }

    QFuture<Result> future = submit(path, label, std::move(failureValue), std::forward<Callable>(callable));
    future.waitForFinished();
    if constexpr (std::is_void_v<Result>)
    {
        return;
    }
    else
    {
        return future.result();
    }
}

template <typename Callable>
auto VdirIoScheduler::submitComposite(const QList<VdirPath> &paths,
                                      const QString &label,
                                      std::invoke_result_t<std::decay_t<Callable>> failureValue,
                                      Callable &&callable) const
    -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>
{
    using Result = std::invoke_result_t<std::decay_t<Callable>>;
    auto completedFailure = [](Result value) {
        QPromise<Result> promise;
        QFuture<Result> future = promise.future();
        promise.start();
        promise.addResult(std::move(value));
        promise.finish();
        return future;
    };

    {
        QMutexLocker locker(&m_mutex);
        if (m_shuttingDown)
        {
            return completedFailure(std::move(failureValue));
        }
    }

    const std::optional<QStringList> scheduledPaths = normalizedCompositePaths(paths, label);
    if (!scheduledPaths)
    {
        return completedFailure(std::move(failureValue));
    }

    return QtConcurrent::run(
        [this, label, scheduledPaths, callable = std::decay_t<Callable>(std::forward<Callable>(callable))]() mutable {
            qCDebug(storageLog) << "Running composite vdir IO job" << label << *scheduledPaths;
            Q_ASSERT_X(!isWorkerThread(),
                       "VdirIoScheduler::submitComposite",
                       "composite orchestration must not run on a vdir worker");
            return callable();
        });
}

template <typename Callable>
auto VdirIoScheduler::submitMultiPath(const QList<VdirPath> &paths,
                                      const QString &label,
                                      std::invoke_result_t<std::decay_t<Callable>> failureValue,
                                      Callable &&callable) const
    -> QFuture<std::invoke_result_t<std::decay_t<Callable>>>
{
    return submitComposite(paths, label, std::move(failureValue), std::forward<Callable>(callable));
}

#endif // VDIRIOSCHEDULER_H
