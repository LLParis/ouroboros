#pragma once
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>

struct Job {
    std::size_t index = 0;
    double input = 0.0;
};

// Unbounded FIFO of jobs for any number of producer and consumer threads.
class JobQueue {
public:
    // Throws std::logic_error if the queue is closed.
    void push(Job job);

    // Blocks until a job is available or the queue is closed. Returns true
    // with the oldest job in `out`. Jobs pushed before close() are never
    // lost: after close, pop keeps returning them, and returns false only
    // once the queue is closed AND empty.
    bool pop(Job& out);

    // Closes the queue. Every thread blocked in pop, however many there are,
    // must return.
    void close();

private:
    std::mutex mu_;
    std::condition_variable cv_;
    std::deque<Job> jobs_;
    bool closed_ = false;
};
