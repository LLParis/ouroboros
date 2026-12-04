#pragma once
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <vector>

// The set of tasks that are ready to run, shared by the worker threads of
// the executor. Every member function may be called from any thread at any
// time.
class ReadyQueue {
public:
    // Adds a task id. Throws std::logic_error if the queue has been closed.
    void push(std::size_t id);

    // Removes and returns the SMALLEST id in the queue. When the queue is
    // empty the call blocks until an id is pushed or the queue is closed.
    // Returns nothing once the queue is closed and empty; ids pushed before
    // close() are still handed out.
    std::optional<std::size_t> pop();

    // Closes the queue and wakes every thread blocked in pop(). Closing
    // twice is harmless.
    void close();

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::size_t> items_;
    bool closed_ = false;
};

