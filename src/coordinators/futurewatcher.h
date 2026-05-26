#ifndef FUTUREWATCHER_H
#define FUTUREWATCHER_H

#include <QFuture>
#include <QFutureWatcher>
#include <QObject>
#include <QPointer>

namespace FutureWatcher {

template <typename T, typename Callback> void watch(QObject *parent, QFuture<T> future, Callback callback)
{
    auto *watcher = new QFutureWatcher<T>(parent);
    QObject::connect(watcher,
                     &QFutureWatcher<T>::finished,
                     parent,
                     [watcher, callback, guard = QPointer<QObject>(parent)]() mutable {
                         if (!guard)
                         {
                             return;
                         }
                         const T result = watcher->result();
                         watcher->deleteLater();
                         callback(result);
                     });
    watcher->setFuture(future);
}

} // namespace FutureWatcher

#endif // FUTUREWATCHER_H
