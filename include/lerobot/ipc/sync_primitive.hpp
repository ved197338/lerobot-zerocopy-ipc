#pragma once

#include "lerobot/ipc/types.hpp"
#include "lerobot/ipc/error.hpp"
#include <pthread.h>
#include <chrono>

namespace lerobot::ipc {

class InterProcessMutex {
public:
    explicit InterProcessMutex(pthread_mutex_t* mutex);
    ~InterProcessMutex() = default;

    void lock();
    bool try_lock();
    void unlock();

    static void init_robust_mutex(pthread_mutex_t* mutex);
    static void destroy_mutex(pthread_mutex_t* mutex);

private:
    pthread_mutex_t* mutex_{nullptr};
};

class InterProcessCondVar {
public:
    explicit InterProcessCondVar(pthread_cond_t* cond);
    ~InterProcessCondVar() = default;

    void notify_one();
    void notify_all();
    bool wait_for(pthread_mutex_t* mutex, uint32_t timeout_ms);

    static void init_condvar(pthread_cond_t* cond);
    static void destroy_condvar(pthread_cond_t* cond);

private:
    pthread_cond_t* cond_{nullptr};
};

class ScopedRobustLock {
public:
    explicit ScopedRobustLock(InterProcessMutex& mutex) : mutex_(mutex) {
        mutex_.lock();
    }
    ~ScopedRobustLock() {
        mutex_.unlock();
    }

    ScopedRobustLock(const ScopedRobustLock&) = delete;
    ScopedRobustLock& operator=(const ScopedRobustLock&) = delete;

private:
    InterProcessMutex& mutex_;
};

} // namespace lerobot::ipc
