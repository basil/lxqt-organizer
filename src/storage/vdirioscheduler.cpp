#include "vdirioscheduler.h"

#include "storagelog.h"

#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QMetaObject>
#include <QObject>
#include <QtGlobal>

#include <algorithm>
#include <utility>

namespace {
constexpr unsigned long ShutdownWaitMsecs = 30000;
}

VdirPath::VdirPath(QString path)
    : m_path(std::move(path))
{}

VdirPath VdirPath::fromCanonicalPath(const QString &path)
{
    return VdirPath(VdirIoScheduler::normalizedPath(path));
}

VdirPath VdirPath::fromCollection(const Collection &collection)
{
    return fromCanonicalPath(collection.canonicalPath.isEmpty() ? collection.path : collection.canonicalPath);
}

VdirIoScheduler::VdirIoScheduler() = default;

VdirIoScheduler::~VdirIoScheduler()
{
    shutdown();
    Q_ASSERT(m_shuttingDown || m_workers.isEmpty());
}

VdirIoScheduler::Worker::~Worker()
{
    requestQuit();
    wait(ShutdownWaitMsecs);
}

void VdirIoScheduler::Worker::requestQuit()
{
    if (!thread || quitPosted)
    {
        return;
    }
    quitPosted = true;

    QThread *workerThread = thread;
    QObject *target = receiver.data();
    if (!target)
    {
        workerThread->quit();
        return;
    }

    QMetaObject::invokeMethod(
        target,
        [target, workerThread]() {
            target->deleteLater();
            workerThread->quit();
        },
        Qt::QueuedConnection);
}

void VdirIoScheduler::Worker::wait(unsigned long timeoutMsecs)
{
    if (!thread)
    {
        receiver = nullptr;
        return;
    }

    if (!thread->wait(timeoutMsecs))
    {
        qWarning(storageLog) << "Timed out waiting for vdir IO worker shutdown; terminating" << path;
        thread->terminate();
        thread->wait();
    }
    receiver = nullptr;
    delete thread;
    thread = nullptr;
}

QString VdirIoScheduler::normalizedPath(const QString &path)
{
    if (path.isEmpty())
    {
        return QString();
    }

    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    if (!canonical.isEmpty() && info.isDir())
    {
        return canonical;
    }
    return QString();
}

std::optional<QStringList> VdirIoScheduler::normalizedCompositePaths(const QList<VdirPath> &paths, const QString &label)
{
    if (paths.isEmpty())
    {
        qWarning(storageLog) << "VdirIoScheduler composite job has no paths" << label;
        return std::nullopt;
    }

    QStringList normalizedPaths;
    normalizedPaths.reserve(paths.size());
    for (const VdirPath &path : paths)
    {
        const QString key = normalizedPath(path.path());
        if (key.isEmpty())
        {
            qWarning(storageLog) << "VdirIoScheduler composite job has an invalid path" << label;
            return std::nullopt;
        }
        normalizedPaths.append(key);
    }

    std::sort(normalizedPaths.begin(), normalizedPaths.end());
    QStringList uniquePaths;
    uniquePaths.reserve(normalizedPaths.size());
    for (const QString &path : std::as_const(normalizedPaths))
    {
        if (!uniquePaths.isEmpty() && uniquePaths.constLast() == path)
        {
            qWarning(storageLog) << "VdirIoScheduler composite job received a duplicate path" << label << path;
            continue;
        }
        uniquePaths.append(path);
    }
    return uniquePaths;
}

std::shared_ptr<VdirIoScheduler::Worker> VdirIoScheduler::workerForPath(const QString &path) const
{
    const QString key = normalizedPath(path);
    if (key.isEmpty())
    {
        qWarning(storageLog) << "VdirIoScheduler cannot schedule IO for an empty path";
        return {};
    }

    QMutexLocker locker(&m_mutex);
    if (m_shuttingDown)
    {
        qWarning(storageLog) << "VdirIoScheduler cannot submit vdir IO after shutdown";
        return {};
    }

    const auto cached = m_workers.constFind(key);
    if (cached != m_workers.constEnd())
    {
        return *cached;
    }

    auto worker = std::make_shared<Worker>();
    worker->path = key;
    worker->thread = new QThread;
    worker->receiver = new QObject;
    worker->receiver->moveToThread(worker->thread);
    worker->thread->setObjectName(QStringLiteral("vdir-io:%1").arg(QFileInfo(key).fileName()));
    worker->thread->start();
    m_workers.insert(key, worker);
    return worker;
}

void VdirIoScheduler::shutdown()
{
    QHash<QString, std::shared_ptr<Worker>> workers;
    {
        QMutexLocker locker(&m_mutex);
        if (m_shuttingDown && m_workers.isEmpty())
        {
            return;
        }
        m_shuttingDown = true;
        workers.swap(m_workers);
    }
    for (const std::shared_ptr<Worker> &worker : std::as_const(workers))
    {
        worker->requestQuit();
    }
    for (const std::shared_ptr<Worker> &worker : std::as_const(workers))
    {
        worker->wait(ShutdownWaitMsecs);
    }
    workers.clear();
}

bool VdirIoScheduler::isWorkerThread() const
{
    const QThread *current = QThread::currentThread();
    QMutexLocker locker(&m_mutex);
    for (auto it = m_workers.cbegin(); it != m_workers.cend(); ++it)
    {
        if (it.value() && it.value()->thread == current)
        {
            return true;
        }
    }
    return false;
}

bool VdirIoScheduler::isWorkerThreadForPath(const VdirPath &path) const
{
    const QString key = normalizedPath(path.path());
    if (key.isEmpty())
    {
        return false;
    }

    const QThread *current = QThread::currentThread();
    QMutexLocker locker(&m_mutex);
    const auto worker = m_workers.constFind(key);
    return worker != m_workers.constEnd() && worker.value() && worker.value()->thread == current;
}
