#include "address_space.hpp"

#include <limits>
#include <stdexcept>

AddressSpace::AddressSpace(std::int64_t base, std::int64_t limit) : base_(base), limit_(limit) {
    if (base < 0 || base > limit) throw std::invalid_argument("AddressSpace: bad range");
}

std::optional<std::int64_t> AddressSpace::allocate(std::int64_t size, std::int64_t align, const std::string& tag) {
    if (size <= 0) throw std::invalid_argument("AddressSpace::allocate: size must be positive");
    if (align <= 0 || (align & (align - 1)) != 0) throw std::invalid_argument("AddressSpace::allocate: bad alignment");
    std::int64_t cursor = base_;
    auto block = blocks_.begin();
    for (;;) {
        std::int64_t gap_end = block == blocks_.end() ? limit_ : block->first;
        std::int64_t start = (cursor / align + 1) * align;
        bool fits = start + size <= gap_end;
        if (fits) {
            blocks_.emplace(start, size);
            tags_.assign(start, start + size, tag);
            used_ += size;
            return start;
        }
        if (block == blocks_.end()) return std::nullopt;
        cursor = block->first + block->second;
        ++block;
    }
}

bool AddressSpace::free(std::int64_t addr) {
    auto it = blocks_.upper_bound(addr);
    if (it == blocks_.begin()) return false;
    --it;
    if (addr >= it->first + it->second) return false;
    std::int64_t lo = 0, hi = 0;
    tags_.bounds_at(addr, lo, hi);
    tags_.erase(lo, hi);
    used_ -= it->second;
    blocks_.erase(it);
    return true;
}

