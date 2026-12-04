#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

// A pool of `capacity` interchangeable resources, identified by the numbers
// 0 .. capacity - 1. A resource is either free or acquired by exactly one
// caller.
//
// Thread safety, for ALL member functions: any number of threads may call
// any mix of them at the same time, without data races (the tests run under
// ThreadSanitizer). How the state is represented is private to
// src/resource_pool.cpp (see Impl) and may be changed freely.
//
// Which resource is handed out: always the free resource with the SMALLEST
// id, no matter in which order resources were released.
//
// Closing: after close() no acquisition succeeds any more, even if resources
// are free. Resources that are still acquired may (and should) be released
// as usual afterwards.
class ResourcePool {
public:
    // Throws std::invalid_argument if capacity == 0.
    explicit ResourcePool(std::size_t capacity);
    ~ResourcePool();
    ResourcePool(const ResourcePool&) = delete;
    ResourcePool& operator=(const ResourcePool&) = delete;

    // Acquires a resource. While none is free the call blocks, for as long
    // as it takes, until a resource is released or the pool is closed.
    // Returns nothing if the pool is closed, whether it was closed before
    // the call or while the call was waiting.
    std::optional<std::size_t> acquire();

    // Like acquire(), but never blocks: returns nothing when no resource is
    // free right now (or the pool is closed).
    std::optional<std::size_t> try_acquire();

    // Like acquire(), but waits at most `timeout`. Returns nothing when the
    // time runs out (never noticeably before it has run out) or the pool is
    // closed. It returns as soon as a resource becomes available or the pool
    // is closed; it does not sit out the rest of the timeout.
    std::optional<std::size_t> acquire_for(std::chrono::milliseconds timeout);

    // Gives a resource back and lets one waiting acquirer proceed.
    // Throws std::invalid_argument if `id` is not currently acquired: an id
    // >= capacity, an id that was never handed out, or one that has already
    // been released. A rejected call changes nothing.
    void release(std::size_t id);

    // Closes the pool and wakes EVERY thread that is blocked in acquire()
    // or acquire_for(); they all return nothing promptly. Closing twice is
    // harmless.
    void close();

    bool closed() const;
    std::size_t capacity() const;
    std::size_t available() const;  // free resources; capacity() - in_use()
    std::size_t in_use() const;     // acquired and not yet released

    struct Stats {
        std::uint64_t acquired = 0;  // successful acquisitions, of all three kinds
        std::uint64_t timeouts = 0;  // acquire_for() calls that ran out of time
        std::size_t peak_in_use = 0; // largest in_use() ever reached
    };
    // Exact whenever no other call is in progress, also after many threads
    // acquired, released and timed out at the same moment.
    Stats stats() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

