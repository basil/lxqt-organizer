#include "vdirchangemonitor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QThread>

VdirChangeMonitor::VdirChangeMonitor(QObject *parent)
    : QObject(parent)
{
    m_changeTimer.setSingleShot(true);
    m_changeTimer.setInterval(200);
    QObject::connect(&m_changeTimer, &QTimer::timeout, this, [this] { flushPendingChanges(); });
    QObject::connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
        scheduleChangedPath(path);
    });
}

void VdirChangeMonitor::setWatchedPaths(const QStringList &paths)
{
    Q_ASSERT(thread() == QThread::currentThread());
    Q_ASSERT(QCoreApplication::instance() && thread() == QCoreApplication::instance()->thread());

    QSet<QString> desiredPaths;
    for (const QString &path : paths)
    {
        const QString normalized = normalizedPath(path);
        if (!normalized.isEmpty())
        {
            desiredPaths.insert(normalized);
        }
    }

    const QStringList files = m_watcher.files();
    if (!files.isEmpty())
    {
        m_watcher.removePaths(files);
    }
    const QStringList directories = m_watcher.directories();
    if (!directories.isEmpty())
    {
        m_watcher.removePaths(directories);
    }

    m_watchedPaths = desiredPaths;
    refreshWatcherPaths();
}

void VdirChangeMonitor::clear()
{
    Q_ASSERT(thread() == QThread::currentThread());
    Q_ASSERT(QCoreApplication::instance() && thread() == QCoreApplication::instance()->thread());

    m_changeTimer.stop();
    m_pendingChangedPaths.clear();
    m_watchedPaths.clear();

    const QStringList files = m_watcher.files();
    if (!files.isEmpty())
    {
        m_watcher.removePaths(files);
    }
    const QStringList directories = m_watcher.directories();
    if (!directories.isEmpty())
    {
        m_watcher.removePaths(directories);
    }
}

void VdirChangeMonitor::scheduleChangedPath(const QString &path)
{
    const QString normalized = normalizedPath(path);
    if (!normalized.isEmpty())
    {
        m_pendingChangedPaths.insert(normalized);
    }
    m_changeTimer.start();
}

void VdirChangeMonitor::flushPendingChanges()
{
    refreshWatcherPaths();

    const QSet<QString> changedPaths = m_pendingChangedPaths;
    m_pendingChangedPaths.clear();
    if (!changedPaths.isEmpty())
    {
        Q_EMIT pathsChanged(changedPaths);
    }
}

void VdirChangeMonitor::refreshWatcherPaths()
{
    QSet<QString> activePaths;
    for (const QString &path : m_watcher.directories())
    {
        activePaths.insert(normalizedPath(path));
    }

    QStringList missingPaths;
    for (const QString &path : std::as_const(m_watchedPaths))
    {
        if (!activePaths.contains(path) && QFileInfo(path).isDir())
        {
            missingPaths.append(path);
        }
    }
    if (!missingPaths.isEmpty())
    {
        m_watcher.addPaths(missingPaths);
    }
}

QString VdirChangeMonitor::normalizedPath(const QString &path)
{
    if (path.isEmpty())
    {
        return QString();
    }

    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    if (!canonical.isEmpty())
    {
        return QDir::cleanPath(canonical);
    }
    return QDir::cleanPath(info.absoluteFilePath());
}
