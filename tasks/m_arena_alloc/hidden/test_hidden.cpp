#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

#include "arena.hpp"
#include "mini_test.hpp"

static bool aligned(const void* p, std::size_t a) { return reinterpret_cast<std::uintptr_t>(p) % a == 0; }

template <typename F>
static bool throws_bad_alloc(F f) {
    try {
        f();
    } catch (const std::bad_alloc&) {
        return true;
    }
    return false;
}

TEST(zero_size_is_non_null_and_aligned) {
    Arena a(32);
    a.alloc(5, 1);
    void* p = a.alloc(0, 64);
    CHECK(p != nullptr);
    CHECK(aligned(p, 64));
}

TEST(reset_then_repeat_adds_no_chunks) {
    Arena a(100);
    std::vector<void*> first;
    for (int i = 0; i < 20; ++i) first.push_back(a.alloc(70, 8));
    first.push_back(a.alloc(5000, 64));
    std::size_t chunks = a.chunk_count();
    for (int round = 0; round < 3; ++round) {
        a.reset();
        for (int i = 0; i < 20; ++i) CHECK(a.alloc(70, 8) == first[i]);
        CHECK(a.alloc(5000, 64) == first[20]);
        CHECK_EQ(a.chunk_count(), chunks);
    }
}

TEST(rewind_across_chunks_reuses_them) {
    Arena a(100);
    char* keep = static_cast<char*>(a.alloc(40, 8));
    std::memset(keep, 9, 40);
    Arena::Mark m = a.mark();
    std::vector<void*> first;
    for (int i = 0; i < 10; ++i) first.push_back(a.alloc(90, 16));
    std::size_t chunks = a.chunk_count();
    a.rewind(m);
    for (int i = 0; i < 10; ++i) CHECK(a.alloc(90, 16) == first[i]);
    CHECK_EQ(a.chunk_count(), chunks);
    CHECK_EQ(int(keep[39]), 9);
}

TEST(huge_size_throws) {
    Arena a(64);
    a.alloc(8);
    CHECK(throws_bad_alloc([&] { a.alloc(SIZE_MAX); }));
    CHECK(throws_bad_alloc([&] { a.alloc(SIZE_MAX - 8, 8); }));
    CHECK(throws_bad_alloc([&] { a.alloc(SIZE_MAX - 40, 64); }));
    CHECK(aligned(a.alloc(8), 16));
}

TEST(array_count_overflow_throws) {
    Arena a(64);
    CHECK(throws_bad_alloc([&] { a.alloc_array<std::uint64_t>(SIZE_MAX / 8 + 2); }));
    CHECK(throws_bad_alloc([&] { a.alloc_n(SIZE_MAX / 2 + 1, 2, 1); }));
    std::uint64_t* ok = a.alloc_array<std::uint64_t>(100);
    ok[99] = 1;
    CHECK_EQ(ok[99], std::uint64_t(1));
}

struct Block {
    unsigned char* p;
    std::size_t size;
    unsigned char fill;
};

static void verify(const std::vector<Block>& blocks) {
    for (const Block& b : blocks)
        for (std::size_t i = 0; i < b.size; ++i) CHECK_EQ(int(b.p[i]), int(b.fill));
}

TEST(random_requests_stay_aligned_and_separate) {
    const std::size_t aligns[] = {1, 2, 4, 8, 16, 32, 64, 256, 4096};
    for (unsigned seed : {1u, 2u, 3u}) {
        std::mt19937 gen(seed);
        Arena a(64 + seed * 200);
        std::vector<Block> blocks;
        std::vector<std::pair<Arena::Mark, std::size_t>> marks;
        for (int step = 0; step < 1500; ++step) {
            unsigned op = gen() % 100;
            if (op < 80) {
                std::size_t size = gen() % 10 == 0 ? gen() % 3000 : gen() % 120;
                std::size_t align = aligns[gen() % 9];
                auto* p = static_cast<unsigned char*>(a.alloc(size, align));
                CHECK(aligned(p, align));
                unsigned char fill = static_cast<unsigned char>(gen());
                std::memset(p, fill, size);
                blocks.push_back({p, size, fill});
            } else if (op < 90) {
                marks.emplace_back(a.mark(), blocks.size());
            } else if (op < 98 && !marks.empty()) {
                std::size_t pick = gen() % marks.size();
                a.rewind(marks[pick].first);
                blocks.resize(marks[pick].second);
                marks.resize(pick + 1);
                verify(blocks);
            } else if (op >= 98) {
                a.reset();
                blocks.clear();
                marks.clear();
            }
        }
        verify(blocks);
    }
}

TEST_MAIN
