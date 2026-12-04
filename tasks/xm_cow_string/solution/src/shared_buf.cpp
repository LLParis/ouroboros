#include "shared_buf.hpp"

#include <new>
#include <stdexcept>

struct SharedBuf {
    std::size_t refs;
    std::size_t cap;
};

static std::size_t g_live = 0;
static std::size_t g_allocations = 0;

std::size_t sb_max_capacity() noexcept { return static_cast<std::size_t>(-1) - sizeof(SharedBuf); }

SharedBuf* sb_alloc(std::size_t cap) {
    if (cap > sb_max_capacity()) throw std::length_error("sb_alloc: capacity too large");
    void* raw = ::operator new(sizeof(SharedBuf) + cap);
    SharedBuf* b = static_cast<SharedBuf*>(raw);
    b->refs = 1;
    b->cap = cap;
    ++g_live;
    ++g_allocations;
    return b;
}

void sb_retain(SharedBuf* b) noexcept {
    if (b) ++b->refs;
}

void sb_release(SharedBuf* b) noexcept {
    if (b && --b->refs == 0) {
        --g_live;
        ::operator delete(b);
    }
}

char* sb_bytes(SharedBuf* b) noexcept { return reinterpret_cast<char*>(b + 1); }
std::size_t sb_capacity(const SharedBuf* b) noexcept { return b->cap; }
std::size_t sb_refs(const SharedBuf* b) noexcept { return b->refs; }
std::size_t sb_live() noexcept { return g_live; }
std::size_t sb_allocations() noexcept { return g_allocations; }

