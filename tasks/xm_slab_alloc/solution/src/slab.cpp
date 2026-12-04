#include "slab.hpp"

#include <algorithm>
#include <cstring>
#include <new>
#include <stdexcept>

static const std::size_t kMax = static_cast<std::size_t>(-1);

Slab::Slab(std::size_t object_size, std::size_t alignment, std::size_t per_block) : align_(alignment), per_block_(per_block) {
    if (object_size == 0) throw std::invalid_argument("Slab: object_size is 0");
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) throw std::invalid_argument("Slab: alignment is not a power of two");
    if (per_block == 0) throw std::invalid_argument("Slab: per_block is 0");
    std::size_t unit = std::max(alignment, alignof(void*));
    if (object_size > kMax - (unit - 1)) throw std::length_error("Slab: slot too large");
    slot_ = (object_size + unit - 1) / unit * unit;
    if (per_block > kMax / slot_) throw std::length_error("Slab: block too large");
}

Slab::~Slab() { release_blocks(); }

void Slab::release_blocks() noexcept {
    for (char* b : blocks_) ::operator delete(b, std::align_val_t{std::max(align_, alignof(void*))});
    blocks_.clear();
    free_ = nullptr;
    fresh_ = 0;
    live_ = 0;
}

Slab::Slab(Slab&& o) noexcept
    : slot_(o.slot_), align_(o.align_), per_block_(o.per_block_), blocks_(std::move(o.blocks_)),
      free_(o.free_), fresh_(o.fresh_), live_(o.live_) {
    o.blocks_.clear();
    o.free_ = nullptr;
    o.fresh_ = 0;
    o.live_ = 0;
}

Slab& Slab::operator=(Slab&& o) noexcept {
    if (this != &o) {
        release_blocks();
        slot_ = o.slot_;
        align_ = o.align_;
        per_block_ = o.per_block_;
        blocks_ = std::move(o.blocks_);
        free_ = o.free_;
        fresh_ = o.fresh_;
        live_ = o.live_;
        o.blocks_.clear();
        o.free_ = nullptr;
        o.fresh_ = 0;
        o.live_ = 0;
    }
    return *this;
}

void* Slab::allocate() {
    if (free_) {
        void* p = free_;
        std::memcpy(&free_, p, sizeof(void*));
        ++live_;
        return p;
    }
    if (blocks_.empty() || fresh_ == per_block_) {
        blocks_.reserve(blocks_.size() + 1);
        blocks_.push_back(static_cast<char*>(::operator new(slot_ * per_block_, std::align_val_t{std::max(align_, alignof(void*))})));
        fresh_ = 0;
    }
    void* p = blocks_.back() + fresh_ * slot_;
    ++fresh_;
    ++live_;
    return p;
}

bool Slab::owns(const void* p) const noexcept {
    const char* c = static_cast<const char*>(p);
    for (const char* b : blocks_) {
        if (c >= b && c < b + slot_ * per_block_) {
            return static_cast<std::size_t>(c - b) % slot_ == 0;
        }
    }
    return false;
}

void Slab::deallocate(void* p) {
    if (!p) return;
    if (!owns(p)) throw std::invalid_argument("Slab::deallocate: not a slot of this slab");
    std::memcpy(p, &free_, sizeof(void*));
    free_ = p;
    --live_;
}

