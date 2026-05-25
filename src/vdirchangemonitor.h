#ifndef VDIRCHANGEMONITOR_H
#define VDIRCHANGEMONITOR_H

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

// @thread GUI; QFileSystemWatcher and QTimer affinity must stay on the GUI thread.
class VdirChangeMonitor : public QObject
{
    Q_OBJECT

public:
    explicit VdirChangeMonitor(QObject *parent = nullptr);

    void setWatchedPaths(const QStringList &paths);
    void clear();

Q_SIGNALS:
    void pathsChanged(const QSet<QString> &paths);

private:
    void scheduleChangedPath(const QString &path);
    void flushPendingChanges();
    void refreshWatcherPaths();

    static QString normalizedPath(const QString &path);

    QFileSystemWatcher m_watcher;
    QTimer m_changeTimer;
    QSet<QString> m_watchedPaths;
    QSet<QString> m_pendingChangedPaths;
};

#endif // VDIRCHANGEMONITOR_H
