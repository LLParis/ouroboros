#include <cstdint>
#include <cstring>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "object_pool.hpp"
#include "slab.hpp"

static const std::size_t kMax = static_cast<std::size_t>(-1);
static bool aligned(const void* p, std::size_t a) { return reinterpret_cast<std::uintptr_t>(p) % a == 0; }

struct Counted {
    static int alive;
    static int fail_at;  // the construction that brings this to 0 throws
    std::string text;
    explicit Counted(int i) : text("counted object number " + std::to_string(i) + ", heap sized") {
        if (fail_at > 0 && --fail_at == 0) throw std::runtime_error("Counted: refused");
        ++alive;
    }
    ~Counted() { --alive; }
};
int Counted::alive = 0;
int Counted::fail_at = 0;

TEST(slot_size_rounding) {
    struct Row { std::size_t size, align, want; };
    const Row rows[] = {{1, 1, 8}, {5, 2, 8}, {8, 8, 8}, {9, 8, 16}, {12, 4, 16}, {20, 4, 24},
                        {24, 16, 32}, {33, 32, 64}, {64, 64, 64}, {100, 1, 104}, {1, 128, 128}};
    for (const Row& r : rows) {
        Slab s(r.size, r.align, 3);
        CHECK_EQ(s.slot_size(), r.want);
        CHECK_EQ(s.alignment(), r.align);
    }
}

TEST(tiny_objects_do_not_trample_each_other) {
    ObjectPool<char> pool(16);
    std::vector<char*> all;
    for (int i = 0; i < 100; ++i) all.push_back(pool.create(static_cast<char>('a' + i % 26)));
    for (int i = 0; i < 100; i += 2) pool.destroy(all[i]);
    for (int i = 1; i < 100; i += 2) CHECK_EQ(*all[i], static_cast<char>('a' + i % 26));
    for (int i = 0; i < 100; i += 2) all[i] = pool.create('#');
    for (int i = 1; i < 100; i += 2) CHECK_EQ(*all[i], static_cast<char>('a' + i % 26));
    CHECK_EQ(pool.slab().block_count(), std::size_t(7));
    Slab odd(3, 1, 5);
    char* a = static_cast<char*>(odd.allocate());
    char* b = static_cast<char*>(odd.allocate());
    CHECK(b == a + 8);
    std::memset(a, 1, 8);
    odd.deallocate(a);
    odd.deallocate(b);
    CHECK(odd.allocate() == b);
    CHECK(odd.allocate() == a);
}

TEST(freed_slots_come_back_newest_first) {
    Slab s(16, 8, 4);
    std::vector<void*> p;
    for (int i = 0; i < 6; ++i) p.push_back(s.allocate());
    s.deallocate(p[1]);
    s.deallocate(p[4]);
    s.deallocate(p[0]);
    CHECK(s.allocate() == p[0]);
    CHECK(s.allocate() == p[4]);
    s.deallocate(p[5]);
    CHECK(s.allocate() == p[5]);
    CHECK(s.allocate() == p[1]);
    char* next = static_cast<char*>(s.allocate());
    CHECK(next == static_cast<char*>(p[5]) + 16);
    CHECK(static_cast<char*>(s.allocate()) == next + 16);
    CHECK_EQ(s.block_count(), std::size_t(2));
    s.allocate();
    CHECK_EQ(s.block_count(), std::size_t(3));
    CHECK_EQ(s.live(), std::size_t(9));
}

TEST(large_alignments_hold_in_every_block) {
    for (std::size_t align : {std::size_t(32), std::size_t(256), std::size_t(4096)}) {
        Slab s(24, align, 2);
        CHECK_EQ(s.slot_size(), align);
        std::vector<void*> all;
        for (int i = 0; i < 7; ++i) {
            void* p = s.allocate();
            CHECK(aligned(p, align));
            std::memset(p, 0x11, s.slot_size());
            all.push_back(p);
        }
        for (void* p : all) s.deallocate(p);
        CHECK_EQ(s.block_count(), std::size_t(4));
        CHECK_EQ(s.live(), std::size_t(0));
    }
}

TEST(only_slot_addresses_are_owned) {
    Slab s(24, 8, 4);
    char* a = static_cast<char*>(s.allocate());
    CHECK(s.owns(a));
    CHECK(s.owns(a + 24));
    CHECK(s.owns(a + 72));
    CHECK(!s.owns(a + 96));
    CHECK(!s.owns(a + 1));
    CHECK(!s.owns(a + 8));
    CHECK(!s.owns(a + 23));
    CHECK(!s.owns(a - 24));
    CHECK(!s.owns(nullptr));
    for (char* bad : {a + 8, a + 16, a + 96}) {
        bool threw = false;
        try { s.deallocate(bad); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(s.live(), std::size_t(1));
    }
    CHECK(static_cast<char*>(s.allocate()) == a + 24);
}

TEST(sizes_that_do_not_fit_are_rejected) {
    struct Row { std::size_t size, align, per_block; };
    const Row rows[] = {{kMax, 8, 1}, {kMax - 2, 8, 1}, {kMax - 6, 1, 1}, {1024, 8, kMax / 512},
                        {16, 8, kMax / 16 + 1}, {8, 8, kMax}, {kMax / 2 + 2, 16, 2}};
    for (const Row& r : rows) {
        bool threw = false;
        try { Slab s(r.size, r.align, r.per_block); } catch (const std::length_error&) { threw = true; }
        CHECK(threw);
    }
    bool invalid_first = false;
    try { Slab s(kMax, 3, 0); } catch (const std::invalid_argument&) { invalid_first = true; }
    CHECK(invalid_first);
    Slab fine(16, 8, kMax / 16);
    CHECK_EQ(fine.block_count(), std::size_t(0));
}

TEST(a_moved_from_slab_starts_over) {
    Slab a(16, 8, 4);
    void* p0 = a.allocate();
    void* p1 = a.allocate();
    a.allocate();
    a.deallocate(p1);
    Slab b(std::move(a));
    CHECK_EQ(a.live(), std::size_t(0));
    CHECK_EQ(a.block_count(), std::size_t(0));
    CHECK_EQ(a.slot_size(), std::size_t(16));
    CHECK_EQ(a.per_block(), std::size_t(4));
    CHECK(!a.owns(p0));
    CHECK_EQ(b.live(), std::size_t(2));
    CHECK(b.owns(p0));
    void* fresh = a.allocate();
    CHECK(!b.owns(fresh));
    CHECK(a.owns(fresh));
    CHECK_EQ(a.block_count(), std::size_t(1));
    CHECK_EQ(a.live(), std::size_t(1));
    CHECK(b.allocate() == p1);
    CHECK_EQ(b.block_count(), std::size_t(1));
    char* second = static_cast<char*>(a.allocate());
    CHECK(second == static_cast<char*>(fresh) + 16);
}

TEST(move_assignment_of_slabs) {
    Slab a(16, 8, 4), b(64, 64, 2);
    void* pa = a.allocate();
    void* pb = b.allocate();
    a = std::move(b);
    CHECK(!a.owns(pa));
    CHECK(a.owns(pb));
    CHECK_EQ(a.slot_size(), std::size_t(64));
    CHECK_EQ(a.live(), std::size_t(1));
    CHECK_EQ(b.block_count(), std::size_t(0));
    CHECK_EQ(b.live(), std::size_t(0));
    Slab& same = a;
    a = std::move(same);
    CHECK(a.owns(pb));
    CHECK_EQ(a.live(), std::size_t(1));
    CHECK_EQ(a.block_count(), std::size_t(1));
    a.deallocate(pb);
    CHECK(a.allocate() == pb);
}

TEST(a_throwing_constructor_gives_the_slot_back) {
    Counted::alive = 0;
    ObjectPool<Counted> pool(4);
    Counted* a = pool.create(1);
    for (int round = 0; round < 6; ++round) {
        Counted::fail_at = 1;
        bool threw = false;
        try { pool.create(2); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(pool.slab().live(), std::size_t(1));
    }
    CHECK_EQ(pool.slab().block_count(), std::size_t(1));
    Counted* b = pool.create(3);
    CHECK(reinterpret_cast<char*>(b) == reinterpret_cast<char*>(a) + pool.slab().slot_size());
    Counted::fail_at = 1;
    bool threw = false;
    try { auto h = pool.make(4); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(pool.slab().live(), std::size_t(2));
    pool.destroy(a);
    pool.destroy(b);
    CHECK_EQ(Counted::alive, 0);
}

TEST(owned_move_assignment_destroys_what_it_held) {
    Counted::alive = 0;
    ObjectPool<Counted> pool(8);
    {
        auto a = pool.make(1);
        auto b = pool.make(2);
        Counted* raw_b = b.get();
        a = std::move(b);
        CHECK_EQ(Counted::alive, 1);
        CHECK_EQ(pool.slab().live(), std::size_t(1));
        CHECK(a.get() == raw_b);
        CHECK(!b);
        auto& same = a;
        a = std::move(same);
        CHECK(a.get() == raw_b);
        CHECK_EQ(Counted::alive, 1);
        a = ObjectPool<Counted>::Owned();
        CHECK(!a);
        CHECK_EQ(Counted::alive, 0);
    }
    CHECK_EQ(pool.slab().live(), std::size_t(0));
}

TEST(release_and_reset) {
    Counted::alive = 0;
    ObjectPool<Counted> pool(8);
    auto h = pool.make(5);
    Counted* raw = h.release();
    CHECK(!h);
    CHECK_EQ(Counted::alive, 1);
    h.reset();
    CHECK_EQ(Counted::alive, 1);
    ObjectPool<Counted>::Owned again(&pool, raw);
    again.reset();
    again.reset();
    CHECK_EQ(Counted::alive, 0);
    CHECK_EQ(pool.slab().live(), std::size_t(0));
}

TEST(destroy_rejects_foreign_objects_untouched) {
    Counted::alive = 0;
    ObjectPool<Counted> pool(4), other(4);
    Counted* mine = pool.create(1);
    Counted* theirs = other.create(2);
    bool threw = false;
    try { pool.destroy(theirs); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(Counted::alive, 2);
    CHECK(theirs->text == "counted object number 2, heap sized");
    CHECK_EQ(other.slab().live(), std::size_t(1));
    other.destroy(theirs);
    pool.destroy(mine);
    CHECK_EQ(Counted::alive, 0);
}

TEST(random_use_matches_a_model) {
    std::mt19937 gen(1357);
    Slab s(40, 16, 5);
    std::vector<char*> held, freed;
    std::size_t made = 0;
    for (int step = 0; step < 4000; ++step) {
        if (held.empty() || gen() % 5 < 3) {
            char* p = static_cast<char*>(s.allocate());
            if (!freed.empty()) {
                CHECK(p == freed.back());
                freed.pop_back();
            } else {
                ++made;
            }
            CHECK(aligned(p, 16));
            std::memset(p, static_cast<int>(step & 0x7F), s.slot_size());
            p[0] = static_cast<char>(held.size() & 0x7F);
            held.push_back(p);
        } else {
            std::size_t k = gen() % held.size();
            char* p = held[k];
            held[k] = held.back();
            held[k][0] = static_cast<char>(k & 0x7F);
            held.pop_back();
            s.deallocate(p);
            freed.push_back(p);
        }
        CHECK_EQ(s.live(), held.size());
        CHECK_EQ(s.block_count(), (made + 4) / 5);
        if (step % 64 == 0) {
            for (std::size_t k = 0; k < held.size(); ++k) CHECK_EQ(held[k][0], static_cast<char>(k & 0x7F));
        }
    }
}

TEST_MAIN

