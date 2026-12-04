#include "lease.hpp"

#include <stdexcept>

Lease::Lease(ResourcePool& pool, std::size_t id) : pool_(&pool), id_(id) {}

Lease::Lease(Lease&& other) noexcept : pool_(other.pool_), id_(other.id_) { other.pool_ = nullptr; }

Lease& Lease::operator=(Lease&& other) noexcept {
    if (this == &other) return *this;
    pool_ = other.pool_;
    id_ = other.id_;
    other.pool_ = nullptr;
    return *this;
}

Lease::~Lease() { reset(); }

std::size_t Lease::id() const {
    if (pool_ == nullptr) throw std::logic_error("Lease: empty");
    return id_;
}

void Lease::reset() {
    if (pool_ == nullptr) return;
    ResourcePool* pool = pool_;
    pool_ = nullptr;
    pool->release(id_);
}

Lease acquire_lease(ResourcePool& pool) {
    const std::optional<std::size_t> id = pool.acquire();
    if (!id.has_value()) return Lease();
    return Lease(pool, *id);
}

bool with_resource(ResourcePool& pool, const std::function<void(std::size_t)>& fn) {
    const std::optional<std::size_t> id = pool.acquire();
    if (!id.has_value()) return false;
    fn(*id);
    pool.release(*id);
    return true;
}

