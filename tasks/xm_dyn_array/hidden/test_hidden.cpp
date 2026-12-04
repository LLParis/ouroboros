#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

#include "dyn_array.hpp"
#include "mini_test.hpp"
#include "tracked.hpp"

static std::string text(int i) { return "hidden element text number " + std::to_string(i) + ", long enough for the heap"; }

template <class A>
static bool holds(const A& a, std::initializer_list<int> want) {
    if (a.size() != want.size()) return false;
    std::size_t i = 0;
    for (int w : want) {
        if (a[i++].value != w) return false;
    }
    return true;
}

// An element that moves without throwing and counts copies.
struct Solid {
    static int copies;
    int value = 0;
    Solid() = default;
    explicit Solid(int v) : value(v) {}
    Solid(const Solid& o) : value(o.value) { ++copies; }
    Solid(Solid&& o) noexcept : value(o.value) { o.value = -1; }
    Solid& operator=(const Solid&) = default;
    Solid& operator=(Solid&& o) noexcept { value = o.value; return *this; }
};
int Solid::copies = 0;

TEST(push_back_of_own_element_while_growing) {
    DynArray<std::string> a;
    for (int i = 0; i < 4; ++i) a.push_back(text(i));
    CHECK_EQ(a.capacity(), std::size_t(4));
    a.push_back(a[0]);
    CHECK_EQ(a.capacity(), std::size_t(8));
    CHECK(a[4] == text(0));
    CHECK(a[0] == text(0));
    for (int i = 5; i < 8; ++i) a.push_back(a[i - 4]);
    a.push_back(a[7]);
    CHECK_EQ(a.capacity(), std::size_t(16));
    CHECK(a[8] == text(3));
    for (int i = 0; i < 4; ++i) CHECK(a[i] == text(i) && a[i + 4] == text(i));
}

TEST(push_back_is_unchanged_when_the_new_copy_throws) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a;
        for (int i = 0; i < 4; ++i) a.push_back(Tracked(i));
        const Tracked* where = a.data();
        Tracked extra(99);
        Tracked::fuse = 1;
        bool threw = false;
        try { a.push_back(extra); } catch (const std::runtime_error&) { threw = true; }
        Tracked::fuse = 0;
        CHECK(threw);
        CHECK(a.data() == where);
        CHECK_EQ(a.capacity(), std::size_t(4));
        CHECK(holds(a, {0, 1, 2, 3}));
        CHECK_EQ(Tracked::live, 5);
        a.push_back(extra);
        CHECK(holds(a, {0, 1, 2, 3, 99}));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(growth_is_unchanged_when_carrying_an_element_throws) {
    for (int burn_at = 1; burn_at <= 5; ++burn_at) {
        Tracked::reset_counters();
        {
            DynArray<Tracked> a;
            for (int i = 0; i < 4; ++i) a.push_back(Tracked(i));
            const Tracked* where = a.data();
            Tracked extra(7);
            Tracked::fuse = burn_at;
            bool threw = false;
            try { a.push_back(extra); } catch (const std::runtime_error&) { threw = true; }
            Tracked::fuse = 0;
            CHECK(threw);
            CHECK(a.data() == where);
            CHECK_EQ(a.capacity(), std::size_t(4));
            CHECK(holds(a, {0, 1, 2, 3}));
            for (int i = 0; i < 4; ++i) CHECK(!a[i].note.empty());
            CHECK_EQ(Tracked::live, 5);
        }
        CHECK_EQ(Tracked::live, 0);
    }
}

TEST(reserve_and_shrink_are_unchanged_on_a_throw) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a;
        for (int i = 0; i < 3; ++i) a.push_back(Tracked(i));
        const Tracked* where = a.data();
        for (int op = 0; op < 2; ++op) {
            Tracked::fuse = 2;
            bool threw = false;
            try {
                if (op == 0) a.reserve(20); else a.shrink_to_fit();
            } catch (const std::runtime_error&) { threw = true; }
            Tracked::fuse = 0;
            CHECK(threw);
            CHECK(a.data() == where);
            CHECK_EQ(a.capacity(), std::size_t(4));
            CHECK(holds(a, {0, 1, 2}));
            CHECK_EQ(Tracked::live, 3);
        }
        a.shrink_to_fit();
        CHECK_EQ(a.capacity(), std::size_t(3));
        CHECK(holds(a, {0, 1, 2}));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(noexcept_movers_are_moved_not_copied) {
    Solid::copies = 0;
    DynArray<Solid> a;
    Solid one(1);
    for (int i = 0; i < 40; ++i) a.push_back(one);
    CHECK_EQ(Solid::copies, 40);
    a.reserve(200);
    a.shrink_to_fit();
    CHECK_EQ(Solid::copies, 40);
    CHECK_EQ(a.capacity(), std::size_t(40));
    for (int i = 0; i < 40; ++i) CHECK_EQ(a[i].value, 1);
}

TEST(copy_assignment_to_itself_changes_nothing) {
    DynArray<std::string> a;
    for (int i = 0; i < 5; ++i) a.push_back(text(i));
    const std::string* where = a.data();
    DynArray<std::string>& same = a;
    a = same;
    CHECK_EQ(a.size(), std::size_t(5));
    CHECK_EQ(a.capacity(), std::size_t(8));
    CHECK(a.data() == where);
    for (int i = 0; i < 5; ++i) CHECK(a[i] == text(i));
}

TEST(copy_assignment_has_exact_capacity_and_replaces_everything) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a, b;
        for (int i = 0; i < 9; ++i) a.push_back(Tracked(i));
        for (int i = 0; i < 3; ++i) b.push_back(Tracked(50 + i));
        a = b;
        CHECK_EQ(a.capacity(), std::size_t(3));
        CHECK(holds(a, {50, 51, 52}));
        CHECK_EQ(Tracked::live, 6);
        DynArray<Tracked> none;
        a = none;
        CHECK_EQ(a.size(), std::size_t(0));
        CHECK_EQ(a.capacity(), std::size_t(0));
        CHECK(a.data() == nullptr);
        CHECK_EQ(Tracked::live, 3);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(copy_assignment_is_unchanged_when_a_copy_throws) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a, b;
        for (int i = 0; i < 3; ++i) a.push_back(Tracked(i));
        for (int i = 0; i < 6; ++i) b.push_back(Tracked(10 + i));
        const Tracked* where = a.data();
        Tracked::fuse = 4;
        bool threw = false;
        try { a = b; } catch (const std::runtime_error&) { threw = true; }
        Tracked::fuse = 0;
        CHECK(threw);
        CHECK(a.data() == where);
        CHECK_EQ(a.capacity(), std::size_t(4));
        CHECK(holds(a, {0, 1, 2}));
        CHECK_EQ(Tracked::live, 9);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(move_assignment_destroys_the_old_elements) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a, b;
        for (int i = 0; i < 5; ++i) a.push_back(Tracked(i));
        for (int i = 0; i < 2; ++i) b.push_back(Tracked(70 + i));
        const Tracked* where = b.data();
        int moves = Tracked::moves, copies = Tracked::copies;
        a = std::move(b);
        CHECK_EQ(Tracked::live, 2);
        CHECK_EQ(Tracked::moves, moves);
        CHECK_EQ(Tracked::copies, copies);
        CHECK(a.data() == where);
        CHECK_EQ(a.capacity(), std::size_t(4));
        CHECK(holds(a, {70, 71}));
        CHECK_EQ(b.size(), std::size_t(0));
        CHECK_EQ(b.capacity(), std::size_t(0));
        CHECK(b.data() == nullptr);
        b.push_back(Tracked(1));
        CHECK_EQ(b.capacity(), std::size_t(4));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(move_assignment_to_itself_changes_nothing) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a;
        for (int i = 0; i < 5; ++i) a.push_back(Tracked(i));
        DynArray<Tracked>& same = a;
        a = std::move(same);
        CHECK_EQ(a.capacity(), std::size_t(8));
        CHECK(holds(a, {0, 1, 2, 3, 4}));
        CHECK_EQ(Tracked::live, 5);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(insert_of_own_element) {
    DynArray<std::string> a;
    for (int i = 0; i < 6; ++i) a.push_back(text(i));
    CHECK_EQ(a.capacity(), std::size_t(8));
    a.insert(1, a[4]);  // the source shifts during the insert
    CHECK(a[1] == text(4));
    CHECK(a[5] == text(4));
    a.insert(3, a[0]);  // the source stays put
    CHECK(a[3] == text(0));
    CHECK_EQ(a.size(), std::size_t(8));
    a.insert(2, a[7]);  // the array is full: grows
    CHECK_EQ(a.capacity(), std::size_t(16));
    CHECK(a[2] == text(5));
    a.insert(9, a[1]);  // append form
    const int want[] = {0, 4, 5, 1, 0, 2, 3, 4, 5, 4};
    CHECK_EQ(a.size(), std::size_t(10));
    for (int i = 0; i < 10; ++i) CHECK(a[i] == text(want[i]));
}

TEST(too_large_requests_throw_length_error) {
    DynArray<std::uint64_t> a;
    for (int i = 0; i < 3; ++i) a.push_back(i + 1);
    const std::uint64_t* where = a.data();
    const std::size_t top = RawBuffer<std::uint64_t>::max_count();
    for (std::size_t n : {top + 1, top + 2, top + top / 2, static_cast<std::size_t>(-1)}) {
        bool threw = false;
        try { a.reserve(n); } catch (const std::length_error&) { threw = true; }
        CHECK(threw);
        CHECK(a.data() == where);
        CHECK_EQ(a.capacity(), std::size_t(4));
        CHECK_EQ(a.size(), std::size_t(3));
    }
    bool threw = false;
    try { RawBuffer<std::uint64_t> b(top + 1); } catch (const std::length_error&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(a[2], std::uint64_t(3));
}

TEST(erase_edges_and_lifetimes) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a;
        for (int i = 0; i < 9; ++i) a.push_back(Tracked(i));
        CHECK_EQ(a.erase(4, 4), std::size_t(4));
        CHECK_EQ(Tracked::live, 9);
        CHECK_EQ(a.erase(7, 9), std::size_t(7));
        CHECK(holds(a, {0, 1, 2, 3, 4, 5, 6}));
        CHECK_EQ(a.erase(0, 1), std::size_t(0));
        CHECK(holds(a, {1, 2, 3, 4, 5, 6}));
        CHECK_EQ(Tracked::live, 6);
        bool threw = false;
        try { a.erase(3, 2); } catch (const std::out_of_range&) { threw = true; }
        CHECK(threw);
        threw = false;
        try { a.erase(5, 7); } catch (const std::out_of_range&) { threw = true; }
        CHECK(threw);
        CHECK(holds(a, {1, 2, 3, 4, 5, 6}));
        CHECK_EQ(a.capacity(), std::size_t(16));
        CHECK_EQ(a.erase(0, 6), std::size_t(0));
        CHECK_EQ(Tracked::live, 0);
        a.shrink_to_fit();
        CHECK(a.data() == nullptr);
        CHECK_EQ(a.capacity(), std::size_t(0));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST_MAIN

