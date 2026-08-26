#include "lerobot/ipc/sync_primitive.hpp"
#include "lerobot/ipc/logger.hpp"
#include <cerrno>
#include <ctime>
#include <system_error>

namespace lerobot::ipc {

InterProcessMutex::InterProcessMutex(pthread_mutex_t* mutex) : mutex_(mutex) {}

void InterProcessMutex::init_robust_mutex(pthread_mutex_t* mutex) {
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    pthread_mutexattr_setrobust(&attr, PTHREAD_MUTEX_ROBUST);

    int res = pthread_mutex_init(mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    if (res != 0) {
        throw IPCException(ErrorCode::ROBUST_MUTEX_INCONSISTENT, "Failed to initialize robust mutex", res);
    }
}

void InterProcessMutex::destroy_mutex(pthread_mutex_t* mutex) {
    if (mutex) {
        pthread_mutex_destroy(mutex);
    }
}

void InterProcessMutex::lock() {
    if (!mutex_) return;
    int res = pthread_mutex_lock(mutex_);
    if (res == EOWNERDEAD) {
        IPC_LOG_WARN("Previous mutex owner died while holding lock. Recovering robust mutex state.");
        pthread_mutex_consistent(mutex_);
    } else if (res != 0) {
        throw IPCException(ErrorCode::ROBUST_MUTEX_INCONSISTENT, "pthread_mutex_lock failed", res);
    }
}

bool InterProcessMutex::try_lock() {
    if (!mutex_) return false;
    int res = pthread_mutex_trylock(mutex_);
    if (res == EOWNERDEAD) {
        IPC_LOG_WARN("Previous mutex owner died during try_lock. Recovering robust mutex state.");
        pthread_mutex_consistent(mutex_);
        return true;
    }
    return (res == 0);
}

void InterProcessMutex::unlock() {
    if (!mutex_) return;
    pthread_mutex_unlock(mutex_);
}

InterProcessCondVar::InterProcessCondVar(pthread_cond_t* cond) : cond_(cond) {}

void InterProcessCondVar::init_condvar(pthread_cond_t* cond) {
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);

    int res = pthread_cond_init(cond, &attr);
    pthread_condattr_destroy(&attr);

    if (res != 0) {
        throw IPCException(ErrorCode::NOT_INITIALIZED, "Failed to initialize process-shared condition variable", res);
    }
}

void InterProcessCondVar::destroy_condvar(pthread_cond_t* cond) {
    if (cond) {
        pthread_cond_destroy(cond);
    }
}

void InterProcessCondVar::notify_one() {
    if (cond_) {
        pthread_cond_signal(cond_);
    }
}

void InterProcessCondVar::notify_all() {
    if (cond_) {
        pthread_cond_broadcast(cond_);
    }
}

bool InterProcessCondVar::wait_for(pthread_mutex_t* mutex, uint32_t timeout_ms) {
    if (!cond_ || !mutex) return false;

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    ts.tv_sec += timeout_ms / 1000;
    ts.tv_nsec += (timeout_ms % 1000) * 1000000;
    if (ts.tv_nsec >= 1000000000) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000;
    }

    int res = pthread_cond_timedwait(cond_, mutex, &ts);
    if (res == EOWNERDEAD) {
        pthread_mutex_consistent(mutex);
        return true;
    }
    return (res == 0);
}

} // namespace lerobot::ipc
