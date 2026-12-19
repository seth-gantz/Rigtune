/**
 *  Cross-thread calls for the generator tests.
 *
 *  ThreadSanitizer only sees synchronisation that it intercepts (pthread,
 *  std::mutex, ...) or that is compiled with instrumentation. Qt 5's queued
 *  and blocking-queued calls synchronise inside libQt5Core (QMutex and
 *  QSemaphore built on futexes and Qt's own atomics), which distribution
 *  builds do not instrument, so TSan reports the hand-off of a posted call
 *  (its captured arguments, the slot object, objects created by the call)
 *  as a data race.
 *
 *  post() and runIn() queue a functor exactly as
 *  QMetaObject::invokeMethod(context, f, Qt::QueuedConnection) does and add
 *  a std::mutex hand-off TSan can see: the caller holds the mutex while
 *  posting and the functor takes it before running. That models only the
 *  ordering Qt's event queue already guarantees (posting happens before the
 *  call runs). A race between a setter running in the target thread and
 *  anything the caller, or a third thread such as the audio callback, does
 *  afterwards is still reported. Module-wide suppressions such as
 *  race:libQt5Core would not be equivalent: TSan matches them against every
 *  frame of both stacks, and every setter runs under Qt's event loop, so
 *  they would hide the real races as well.
 */
#ifndef OSM_TESTS_THREADUTIL_H
#define OSM_TESTS_THREADUTIL_H

#include <condition_variable>
#include <mutex>
#include <utility>

#include <QMetaObject>
#include <QObject>
#include <QThread>

namespace osmtest {

inline std::mutex &handoffMutex()
{
    static std::mutex mutex;
    return mutex;
}

//! QMetaObject::invokeMethod(context, f, Qt::QueuedConnection), visible to TSan.
template <typename F>
void post(QObject *context, F &&f)
{
    std::lock_guard<std::mutex> lock(handoffMutex());
    QMetaObject::invokeMethod(context, [f = std::forward<F>(f)]() mutable {
        { std::lock_guard<std::mutex> seen(handoffMutex()); }
        f();
    }, Qt::QueuedConnection);
}

//! QMetaObject::invokeMethod(context, f, Qt::BlockingQueuedConnection),
//! visible to TSan: runs f in context's thread and returns once it finished.
template <typename F>
void runIn(QObject *context, F &&f)
{
    Q_ASSERT(context->thread() != QThread::currentThread());
    std::mutex mutex;
    std::condition_variable finished;
    bool done = false;
    post(context, [&]() {
        f();
        std::lock_guard<std::mutex> lock(mutex);
        done = true;
        finished.notify_one();
    });
    std::unique_lock<std::mutex> lock(mutex);
    finished.wait(lock, [&]() { return done; });
}

} // namespace osmtest

#endif // OSM_TESTS_THREADUTIL_H
