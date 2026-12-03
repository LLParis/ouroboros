#include "pool.hpp"

#include <algorithm>
#include <stdexcept>

ThreadPool::ThreadPool(std::size_t workers) {
    for (std::size_t i = 0; i < std::max<std::size_t>(workers, 1); ++i) threads_.emplace_back([this] { run(); });
}

ThreadPool::~ThreadPool() { shutdown(); }

void ThreadPool::submit(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(mu_);
        if (stop_) throw std::runtime_error("pool is shutting down");
        queue_.push_back(std::move(task));
    }
    work_cv_.notify_one();
}

std::size_t ThreadPool::pending() const {
    std::lock_guard<std::mutex> lock(mu_);
    return queue_.size() + running_;
}

void ThreadPool::wait_idle() {
    std::unique_lock<std::mutex> lock(mu_);
    idle_cv_.wait(lock, [this] { return queue_.empty() && running_ == 0; });
}

std::size_t ThreadPool::failed() const {
    std::lock_guard<std::mutex> lock(mu_);
    return failed_;
}

bool ThreadPool::stopping() const {
    std::lock_guard<std::mutex> lock(mu_);
    return stop_;
}

void ThreadPool::run() {
    while (true) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mu_);
            work_cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
            if (queue_.empty()) return;
            task = std::move(queue_.front());
            queue_.pop_front();
            ++running_;
        }
        bool threw = false;
        try {
            task();
        } catch (...) {
            threw = true;
        }
        std::lock_guard<std::mutex> lock(mu_);
        --running_;
        if (threw) ++failed_;
        if (queue_.empty() && running_ == 0) idle_cv_.notify_all();
    }
}

void ThreadPool::shutdown() {
    {
        std::lock_guard<std::mutex> lock(mu_);
        stop_ = true;
    }
    work_cv_.notify_all();
    std::call_once(joined_, [this] {
        for (std::thread& t : threads_) t.join();
    });
}
