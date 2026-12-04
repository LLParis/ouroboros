#include <cstdint>
#include <cstring>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "mini_test.hpp"
#include "object_pool.hpp"
#include "slab.hpp"

static bool aligned(const void* p, std::size_t a) { return reinterpret_cast<std::uintptr_t>(p) % a == 0; }

struct Named {
    std::string name;
    int id;
    Named(std::string n, int i) : name(std::move(n)), id(i) {}
};

struct alignas(64) Wide {
    double lanes[8];
};

TEST(slots_of_a_block_sit_side_by_side) {
    Slab s(24, 8, 4);
    CHECK_EQ(s.slot_size(), std::size_t(24));
    CHECK_EQ(s.block_count(), std::size_t(0));
    char* first = static_cast<char*>(s.allocate());
    for (int i = 1; i < 4; ++i) CHECK(static_cast<char*>(s.allocate()) == first + 24 * i);
    CHECK_EQ(s.block_count(), std::size_t(1));
    CHECK_EQ(s.live(), std::size_t(4));
}

TEST(a_full_block_is_followed_by_a_new_one) {
    Slab s(32, 8, 4);
    std::set<void*> seen;
    for (int i = 0; i < 9; ++i) {
        void* p = s.allocate();
        std::memset(p, 0x5A, s.slot_size());
        CHECK(seen.insert(p).second);
        CHECK(s.owns(p));
    }
    CHECK_EQ(s.block_count(), std::size_t(3));
    CHECK_EQ(s.live(), std::size_t(9));
}

TEST(a_freed_slot_is_used_again) {
    Slab s(16, 8, 8);
    void* a = s.allocate();
    void* b = s.allocate();
    s.deallocate(a);
    CHECK_EQ(s.live(), std::size_t(1));
    CHECK(s.allocate() == a);
    CHECK(b != a);
    CHECK_EQ(s.block_count(), std::size_t(1));
}

TEST(over_aligned_objects_are_aligned) {
    ObjectPool<Wide> pool(3);
    for (int i = 0; i < 10; ++i) {
        Wide* w = pool.create();
        CHECK(aligned(w, 64));
        w->lanes[7] = i;
    }
    CHECK_EQ(pool.slab().block_count(), std::size_t(4));
    CHECK_EQ(pool.slab().slot_size(), std::size_t(64));
    Slab pages(100, 4096, 2);
    for (int i = 0; i < 5; ++i) CHECK(aligned(pages.allocate(), 4096));
    CHECK_EQ(pages.slot_size(), std::size_t(4096));
}

TEST(pooled_objects_are_built_and_destroyed) {
    ObjectPool<Named> pool(4);
    Named* a = pool.create("the first pooled object, with a long name", 1);
    Named* b = pool.create("the second pooled object, with a long name", 2);
    CHECK(a->name == "the first pooled object, with a long name");
    CHECK_EQ(b->id, 2);
    pool.destroy(a);
    pool.destroy(b);
    pool.destroy(nullptr);
    CHECK_EQ(pool.slab().live(), std::size_t(0));
}

TEST(an_owned_handle_cleans_up) {
    ObjectPool<Named> pool(4);
    {
        auto h = pool.make("held by a handle until the scope ends here", 7);
        CHECK(h);
        CHECK_EQ(h->id, 7);
        auto moved = std::move(h);
        CHECK(!h);
        CHECK(moved->name == "held by a handle until the scope ends here");
        CHECK_EQ(pool.slab().live(), std::size_t(1));
    }
    CHECK_EQ(pool.slab().live(), std::size_t(0));
}

TEST(bad_arguments_are_rejected) {
    for (int which = 0; which < 4; ++which) {
        bool threw = false;
        try {
            if (which == 0) Slab s(0, 8, 4);
            if (which == 1) Slab s(16, 12, 4);
            if (which == 2) Slab s(16, 0, 4);
            if (which == 3) Slab s(16, 8, 0);
        } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }
}

TEST(foreign_pointers_are_rejected) {
    Slab s(16, 8, 4), other(16, 8, 4);
    void* p = s.allocate();
    void* q = other.allocate();
    int local = 0;
    bool threw = false;
    try { s.deallocate(q); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CHECK(!s.owns(&local));
    s.deallocate(nullptr);
    CHECK_EQ(s.live(), std::size_t(1));
    s.deallocate(p);
    other.deallocate(q);
}

TEST_MAIN

