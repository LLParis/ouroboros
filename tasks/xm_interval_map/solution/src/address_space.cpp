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
        std::int64_t rem = cursor % align;
        std::int64_t pad = rem == 0 ? 0 : align - rem;
        if (cursor > std::numeric_limits<std::int64_t>::max() - pad) return std::nullopt;
        std::int64_t start = cursor + pad;
        bool fits = start <= gap_end && gap_end - start >= size;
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
    auto it = blocks_.find(addr);
    if (it == blocks_.end()) return false;
    tags_.erase(it->first, it->first + it->second);
    used_ -= it->second;
    blocks_.erase(it);
    return true;
}

