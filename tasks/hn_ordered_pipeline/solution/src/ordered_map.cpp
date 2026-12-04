#include "ordered_map.hpp"

#include <stdexcept>

OrderedMap::OrderedMap(std::size_t workers, std::size_t window, Fn fn, Sink sink)
    : window_(window), fn_(std::move(fn)), sink_(std::move(sink)), buffer_(window == 0 ? 1 : window) {
    if (workers == 0 || window == 0) throw std::invalid_argument("workers and window must be positive");
    for (std::size_t i = 0; i < workers; ++i) threads_.emplace_back([this] { work(); });
}

OrderedMap::~OrderedMap() {
    try {
        finish();
    } catch (...) {
    }
}

void OrderedMap::submit(double input) {
    std::size_t index = 0;
    {
        std::unique_lock<std::mutex> lock(mu_);
        if (finished_) throw std::logic_error("submit after finish");
        space_.wait(lock, [this] { return failed_ || submitted_ - delivered_ < window_; });
        if (failed_) return;
        index = submitted_++;
    }
    jobs_.push(Job{index, input});
}

void OrderedMap::finish() {
    bool join = false;
    {
        std::lock_guard<std::mutex> lock(mu_);
        finished_ = true;
        join = !joined_;
        joined_ = true;
    }
    if (join) {
        jobs_.close();
        for (std::thread& t : threads_) t.join();
    }
    std::lock_guard<std::mutex> lock(mu_);
    if (error_) std::rethrow_exception(error_);
}

std::size_t OrderedMap::delivered() const {
    std::lock_guard<std::mutex> lock(mu_);
    return delivered_;
}

void OrderedMap::work() {
    Job job;
    while (jobs_.pop(job)) {
        double value = 0.0;
        try {
            value = fn_(job.input);
        } catch (...) {
            fail(job.index, std::current_exception());
            continue;
        }
        complete(job.index, value);
    }
}

void OrderedMap::complete(std::size_t index, double value) {
    std::unique_lock<std::mutex> lock(mu_);
    buffer_.put(index, value);
    if (delivering_) return;
    delivering_ = true;
    while (true) {
        if (failed_ && buffer_.next() >= fail_index_) break;
        const std::size_t at = buffer_.next();
        double ready = 0.0;
        if (!buffer_.pop_ready(ready)) break;
        lock.unlock();
        sink_(at, ready);
        lock.lock();
        ++delivered_;
        space_.notify_all();
    }
    delivering_ = false;
}

void OrderedMap::fail(std::size_t index, std::exception_ptr error) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!failed_ || index < fail_index_) {
        fail_index_ = index;
        error_ = error;
    }
    failed_ = true;
    space_.notify_all();
}
