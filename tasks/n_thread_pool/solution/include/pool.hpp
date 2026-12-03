#pragma once
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

// Fixed-size pool of worker threads. Every member may be called from any thread.
class ThreadPool {
public:
    // Starts the workers; at least one.
    explicit ThreadPool(std::size_t workers);

    // Calls shutdown().
    ~ThreadPool();

    // Queues a task. Tasks may themselves submit tasks. Throws std::runtime_error
    // once shutdown has begun.
    void submit(std::function<void()> task);

    // Tasks submitted and not yet finished: queued ones plus running ones.
    std::size_t pending() const;

    // Blocks until pending() is 0, including tasks submitted by running tasks.
    void wait_idle();

    // How many tasks have thrown. A task's exception is caught and counted, and
    // its worker carries on with the next task.
    std::size_t failed() const;

    // True once shutdown() has been called.
    bool stopping() const;

    // Stops accepting tasks, lets the workers finish every task already queued,
    // and joins them. May be called any number of times, including by several
    // threads at once; every call returns only after all workers have exited.
    void shutdown();

private:
    void run();
    mutable std::mutex mu_;
    std::condition_variable work_cv_, idle_cv_;
    std::deque<std::function<void()>> queue_;
    std::vector<std::thread> threads_;
    std::size_t running_ = 0, failed_ = 0;
    bool stop_ = false;
    std::once_flag joined_;
};
