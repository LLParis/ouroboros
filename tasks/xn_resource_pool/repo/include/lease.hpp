#pragma once
#include <cstddef>
#include <functional>

#include "resource_pool.hpp"

// Owns one acquired resource of a pool and releases it when destroyed, so
// that a resource cannot leak on an early return or an exception. A Lease is
// either empty or holds exactly one resource; a resource is never released
// twice and never forgotten.
class Lease {
public:
    Lease() = default;  // empty

    // Takes over a resource that the caller has already acquired from pool.
    Lease(ResourcePool& pool, std::size_t id);

    // Moving transfers the resource; the source is empty afterwards. A lease
    // that is assigned to first releases the resource it holds, if any.
    // Assigning a lease to itself changes nothing.
    Lease(Lease&& other) noexcept;
    Lease& operator=(Lease&& other) noexcept;
    Lease(const Lease&) = delete;
    Lease& operator=(const Lease&) = delete;

    // Releases the resource, if any.
    ~Lease();

    bool holds() const { return pool_ != nullptr; }

    // The id of the held resource. Throws std::logic_error if empty.
    std::size_t id() const;

    // Releases the resource now and leaves the lease empty. Does nothing if
    // the lease is already empty.
    void reset();

private:
    ResourcePool* pool_ = nullptr;
    std::size_t id_ = 0;
};

// Acquires a resource (blocking like ResourcePool::acquire) and returns a
// lease for it; returns an empty lease if the pool is closed.
Lease acquire_lease(ResourcePool& pool);

// Acquires a resource (blocking), calls fn(id) and releases the resource
// again, whether fn returns normally or throws; an exception thrown by fn
// propagates to the caller after the resource has been released. Returns
// true if fn was called and returned, false, without calling fn, if the pool
// is closed.
bool with_resource(ResourcePool& pool, const std::function<void(std::size_t)>& fn);

