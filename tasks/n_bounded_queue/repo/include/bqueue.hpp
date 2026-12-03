#pragma once
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <vector>

// Bounded blocking FIFO for any number of producers and consumers.
class BoundedQueue {
public:
    // Any capacity of at least 1 works. Throws std::invalid_argument for 0.
    explicit BoundedQueue(std::size_t capacity);

    // Blocks while the queue is full. Returns false, adding nothing, if the queue
    // is closed, including when it is closed while this call waits.
    bool push(int value);

    // Adds all values in order as one step, with nothing else in between, once
    // there is room for all of them. Same blocking and close rules as push.
    // Throws std::invalid_argument if values has more entries than the capacity.
    bool push_all(const std::vector<int>& values);

    // Blocks while the queue is empty and open, then removes the oldest value.
    // After close, the values still queued are returned in order; once none
    // are left it returns std::nullopt without blocking.
    std::optional<int> pop();

    // Closes the queue and wakes every thread blocked in push, push_all or pop.
    void close();

    std::size_t size() const;

    // How many threads are inside pop, or inside push or push_all, waiting.
    std::size_t waiting_pops() const;
    std::size_t waiting_pushes() const;

private:
    mutable std::mutex mu_;
    std::condition_variable not_empty_, not_full_;
    std::vector<int> buf_;
    std::size_t head_ = 0, tail_ = 0, count_ = 0;
    std::size_t waiting_pops_ = 0, waiting_pushes_ = 0;
    bool closed_ = false;
};
