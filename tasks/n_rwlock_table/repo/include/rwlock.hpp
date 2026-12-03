#pragma once
#include <condition_variable>
#include <cstddef>
#include <mutex>

// Reader-writer lock that prefers writers: while a writer holds the lock or is
// waiting for it, readers that arrive wait too. When a writer leaves and no
// other writer is waiting, every waiting reader is let in together.
class RwLock {
public:
    void lock_shared();
    void unlock_shared();
    // Takes a shared hold only if lock_shared() would not have to wait.
    bool try_lock_shared();
    void lock();
    void unlock();

    // Threads currently waiting inside lock_shared() and lock().
    std::size_t waiting_readers() const;
    std::size_t waiting_writers() const;

private:
    mutable std::mutex mu_;
    std::condition_variable readers_cv_, writers_cv_;
    std::size_t readers_ = 0, waiting_readers_ = 0, waiting_writers_ = 0;
    bool writer_ = false;
};
