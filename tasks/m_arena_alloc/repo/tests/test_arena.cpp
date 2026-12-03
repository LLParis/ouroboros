#include <cstdint>
#include <cstring>

#include "arena.hpp"
#include "mini_test.hpp"

static bool aligned(const void* p, std::size_t a) { return reinterpret_cast<std::uintptr_t>(p) % a == 0; }

TEST(blocks_do_not_overlap) {
    Arena a(128);
    char* x = static_cast<char*>(a.alloc(100));
    char* y = static_cast<char*>(a.alloc(100));
    std::memset(x, 1, 100);
    std::memset(y, 2, 100);
    CHECK_EQ(int(x[99]), 1);
    CHECK(aligned(x, 16) && aligned(y, 16));
    CHECK_EQ(a.chunk_count(), std::size_t(2));
}

TEST(bad_alignment_rejected) {
    Arena a(64);
    bool threw = false;
    try {
        a.alloc(8, 24);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(rewind_gives_back_the_same_address) {
    Arena a(256);
    a.alloc(10, 1);
    Arena::Mark m = a.mark();
    void* first = a.alloc(24, 8);
    a.rewind(m);
    CHECK(a.alloc(24, 8) == first);
}

TEST(strict_alignment_requests) {
    Arena a(10000);
    for (std::size_t align : {32u, 64u, 128u, 4096u}) {
        a.alloc(3, 1);
        CHECK(aligned(a.alloc(10, align), align));
    }
}

TEST(padding_near_the_end_of_a_chunk) {
    Arena a(64);
    a.alloc(61, 1);
    char* tail = static_cast<char*>(a.alloc(3, 8));
    std::memset(tail, 7, 3);
    CHECK(aligned(tail, 8));
    char* big = static_cast<char*>(a.alloc(1000, 512));
    std::memset(big, 7, 1000);
    CHECK(aligned(big, 512));
}

TEST_MAIN

