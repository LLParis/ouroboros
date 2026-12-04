#pragma once
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "job_queue.hpp"
#include "reorder_buffer.hpp"

// Applies fn to a stream of inputs on `workers` threads and hands the
// results to `sink` in the order of submission.
//
// One thread, the producer, calls submit() and finish(). Input number i (the
// i-th call of submit, counting from 0) is item i.
//
// Guarantees, for every interleaving of the worker threads:
//  1. Order. sink(i, fn(input i)) is called exactly once per delivered item,
//     in increasing i with no gaps, and two sink calls never overlap in
//     time. sink may be called on any thread. sink does not throw.
//  2. Window. An item is "open" from the moment its submit() call returns
//     until its sink call has returned. At most `window` items are open at
//     any time; submit() blocks while admitting one more would exceed that.
//  3. Completion. finish() returns after every submitted item was delivered
//     and all workers have stopped. It may be called again, and the
//     destructor finishes too if finish() was not called. Workers that are
//     idle at that time must stop as well.
//  4. Failure. If fn throws for one or more items, let k be the LOWEST index
//     among them. Items 0 .. k - 1 are still delivered, in order; item k and
//     all later items are never delivered (fn may or may not run for later
//     items). Every call of finish() then throws the exception that fn threw
//     for item k. Once a failure exists, submit() no longer blocks: it
//     returns at once and the item is dropped.
//  5. The destructor never throws and never terminates the program, also
//     after a failure that was not collected with finish().
//  6. delivered() may be called from any thread at any time.
class OrderedMap {
public:
    using Fn = std::function<double(double)>;
    using Sink = std::function<void(std::size_t, double)>;

    // Throws std::invalid_argument if workers or window is 0.
    OrderedMap(std::size_t workers, std::size_t window, Fn fn, Sink sink);
    ~OrderedMap();

    OrderedMap(const OrderedMap&) = delete;
    OrderedMap& operator=(const OrderedMap&) = delete;

    // Throws std::logic_error if finish() was already called.
    void submit(double input);

    void finish();

    // Number of sink calls that have returned.
    std::size_t delivered() const;

private:
    void work();
    void complete(std::size_t index, double value);
    void fail(std::size_t index, std::exception_ptr error);

    const std::size_t window_;
    Fn fn_;
    Sink sink_;
    mutable std::mutex mu_;
    std::condition_variable space_;
    JobQueue jobs_;
    ReorderBuffer buffer_;
    std::vector<std::thread> threads_;
    std::size_t submitted_ = 0, delivered_ = 0;
    bool delivering_ = false, finished_ = false, joined_ = false;
    bool failed_ = false;
    std::size_t fail_index_ = 0;
    std::exception_ptr error_;
};
