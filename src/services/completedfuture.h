#ifndef COMPLETEDFUTURE_H
#define COMPLETEDFUTURE_H

#include <QFuture>
#include <QPromise>

#include <utility>

namespace CalendarIoUtils {

template <typename Result> QFuture<Result> completedFuture(Result result)
{
    QPromise<Result> promise;
    QFuture<Result> future = promise.future();
    promise.start();
    promise.addResult(std::move(result));
    promise.finish();
    return future;
}

} // namespace CalendarIoUtils

#endif // COMPLETEDFUTURE_H
