#include "rwlock.hpp"

void RwLock::lock_shared() {
    std::unique_lock<std::mutex> lock(mu_);
    ++waiting_readers_;
    readers_cv_.wait(lock, [this] { return !writer_ && waiting_writers_ == 0; });
    --waiting_readers_;
    ++readers_;
}

void RwLock::unlock_shared() {
    std::lock_guard<std::mutex> lock(mu_);
    if (--readers_ == 0) writers_cv_.notify_one();
}

bool RwLock::try_lock_shared() {
    std::lock_guard<std::mutex> lock(mu_);
    if (writer_ || waiting_writers_ > 0) return false;
    ++readers_;
    return true;
}

void RwLock::lock() {
    std::unique_lock<std::mutex> lock(mu_);
    ++waiting_writers_;
    writers_cv_.wait(lock, [this] { return !writer_ && readers_ == 0; });
    --waiting_writers_;
    writer_ = true;
}

void RwLock::unlock() {
    std::lock_guard<std::mutex> lock(mu_);
    writer_ = false;
    if (waiting_writers_ > 0) {
        writers_cv_.notify_one();
    } else {
        readers_cv_.notify_all();
    }
}

std::size_t RwLock::waiting_readers() const {
    std::lock_guard<std::mutex> lock(mu_);
    return waiting_readers_;
}

std::size_t RwLock::waiting_writers() const {
    std::lock_guard<std::mutex> lock(mu_);
    return waiting_writers_;
}
