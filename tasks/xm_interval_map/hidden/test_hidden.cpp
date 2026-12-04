#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "address_space.hpp"
#include "interval_map.hpp"
#include "mini_test.hpp"

using Seg = IntervalMap::Segment;
using Segs = std::vector<Seg>;
using Addr = std::optional<std::int64_t>;

static const std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
static const std::int64_t kMax = std::numeric_limits<std::int64_t>::max();

static std::string val(const char* name) { return std::string(name) + ": a hidden value that is long enough to live on the heap"; }

TEST(merging_with_the_right_neighbour) {
    IntervalMap m;
    m.assign(10, 20, val("a"));
    m.assign(0, 10, val("a"));
    CHECK(m.segments() == (Segs{{0, 20, val("a")}}));
    m.assign(30, 40, val("b"));
    m.assign(25, 32, val("b"));
    CHECK(m.segments() == (Segs{{0, 20, val("a")}, {25, 40, val("b")}}));
    m.assign(20, 25, val("b"));
    CHECK(m.segments() == (Segs{{0, 20, val("a")}, {20, 40, val("b")}}));
}

TEST(bridging_two_equal_segments) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(20, 30, val("a"));
    m.assign(10, 20, val("a"));
    CHECK(m.segments() == (Segs{{0, 30, val("a")}}));
    m.assign(12, 18, val("b"));
    CHECK_EQ(m.segment_count(), std::size_t(3));
    m.assign(12, 18, val("a"));
    CHECK(m.segments() == (Segs{{0, 30, val("a")}}));
    m.assign(5, 25, val("a"));
    m.assign(0, 30, val("a"));
    m.assign(-5, 3, val("a"));
    m.assign(29, 35, val("a"));
    CHECK(m.segments() == (Segs{{-5, 35, val("a")}}));
}

TEST(replacing_a_run_merges_both_ends) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(10, 20, val("b"));
    m.assign(20, 30, val("c"));
    m.assign(30, 40, val("a"));
    m.assign(8, 33, val("a"));
    CHECK(m.segments() == (Segs{{0, 40, val("a")}}));
    m.erase(10, 20);
    m.assign(10, 20, val("z"));
    m.assign(10, 20, val("a"));
    CHECK_EQ(m.segment_count(), std::size_t(1));
    m.erase(10, 20);
    m.assign(9, 21, val("a"));
    CHECK(m.segments() == (Segs{{0, 40, val("a")}}));
}

TEST(assigning_a_stored_value) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(10, 20, val("b"));
    m.assign(20, 30, val("c"));
    m.assign(0, 30, *m.find(15));
    CHECK(m.segments() == (Segs{{0, 30, val("b")}}));
    m.assign(10, 20, val("x"));
    m.assign(5, 25, *m.find(12));
    CHECK(m.segments() == (Segs{{0, 5, val("b")}, {5, 25, val("x")}, {25, 30, val("b")}}));
    m.assign(0, 40, *m.find(27));
    CHECK(m.segments() == (Segs{{0, 40, val("b")}}));
    m.assign(10, 12, *m.find(0));
    CHECK_EQ(m.segment_count(), std::size_t(1));
    m.assign(50, 60, val("y"));
    m.assign(45, 55, *m.find(59));
    CHECK(m.segments() == (Segs{{0, 40, val("b")}, {45, 60, val("y")}}));
    m.assign(44, 46, *m.find(50));
    CHECK(*m.find(44) == val("y"));
    CHECK_EQ(m.segment_count(), std::size_t(2));
}

TEST(covered_sees_gaps_in_the_middle) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(20, 30, val("b"));
    CHECK(!m.covered(5, 25));
    CHECK(!m.covered(0, 30));
    CHECK(!m.covered(9, 21));
    CHECK(m.covered(20, 30));
    CHECK(!m.covered(10, 20));
    CHECK(!m.covered(10, 11));
    m.assign(10, 19, val("c"));
    CHECK(!m.covered(0, 30));
    CHECK(m.covered(0, 19));
    m.assign(19, 20, val("d"));
    CHECK(m.covered(0, 30));
    CHECK(!m.covered(0, 31));
    CHECK(m.covered(40, 40));
    CHECK(m.covered(50, 45));
    IntervalMap none;
    CHECK(!none.covered(0, 1));
    CHECK(none.covered(1, 1));
}

TEST(the_whole_integer_range) {
    IntervalMap m;
    m.assign(kMin, kMax, val("all"));
    CHECK(*m.find(kMin) == val("all"));
    CHECK(*m.find(0) == val("all"));
    CHECK(*m.find(kMax - 1) == val("all"));
    CHECK(m.find(kMax) == nullptr);
    CHECK(m.covered(kMin, kMax));
    m.assign(kMin, kMin + 1, val("first"));
    m.assign(kMax - 1, kMax, val("last"));
    CHECK(m.segments() == (Segs{{kMin, kMin + 1, val("first")}, {kMin + 1, kMax - 1, val("all")}, {kMax - 1, kMax, val("last")}}));
    CHECK(m.covered(kMin, kMax));
    m.erase(kMin, 0);
    CHECK(m.find(kMin) == nullptr);
    CHECK(m.find(-1) == nullptr);
    CHECK(*m.find(0) == val("all"));
    CHECK(!m.covered(kMin, kMax));
    CHECK(m.covered(0, kMax));
    std::int64_t lo = 1, hi = 1;
    CHECK(m.bounds_at(kMax - 1, lo, hi));
    CHECK_EQ(lo, kMax - 1);
    CHECK_EQ(hi, kMax);
    m.erase(kMin, kMax);
    CHECK(m.empty());
}

TEST(erase_trims_and_splits) {
    IntervalMap m;
    m.assign(0, 100, val("a"));
    m.erase(0, 10);
    m.erase(90, 100);
    m.erase(40, 60);
    CHECK(m.segments() == (Segs{{10, 40, val("a")}, {60, 90, val("a")}}));
    m.erase(40, 60);
    m.erase(0, 10);
    m.erase(95, 200);
    CHECK_EQ(m.segment_count(), std::size_t(2));
    m.erase(39, 61);
    CHECK(m.segments() == (Segs{{10, 39, val("a")}, {61, 90, val("a")}}));
    m.assign(39, 61, val("a"));
    CHECK(m.segments() == (Segs{{10, 90, val("a")}}));
    m.erase(10, 90);
    CHECK(m.empty());
}

TEST(random_assignments_match_a_model) {
    std::mt19937 gen(112233);
    const char* names[] = {"a", "b", "c"};
    IntervalMap m;
    std::vector<int> cells(120, -1);
    for (int step = 0; step < 4000; ++step) {
        int lo = static_cast<int>(gen() % 120), hi = static_cast<int>(gen() % 121);
        if (gen() % 4 == 0) {
            m.erase(lo, hi);
            for (int x = lo; x < hi; ++x) cells[x] = -1;
        } else if (gen() % 6 == 0 && m.find(lo) != nullptr) {
            int which = cells[lo];
            int a = static_cast<int>(gen() % 120), b = static_cast<int>(gen() % 121);
            m.assign(a, b, *m.find(lo));
            for (int x = a; x < b; ++x) cells[x] = which;
        } else {
            int which = static_cast<int>(gen() % 3);
            m.assign(lo, hi, val(names[which]));
            for (int x = lo; x < hi; ++x) cells[x] = which;
        }
        Segs want;
        for (int x = 0; x < 120; ++x) {
            if (cells[x] < 0) continue;
            if (!want.empty() && want.back().hi == x && want.back().value == val(names[cells[x]])) {
                want.back().hi = x + 1;
            } else {
                want.push_back(Seg{x, x + 1, val(names[cells[x]])});
            }
        }
        CHECK(m.segments() == want);
        int a = static_cast<int>(gen() % 120), b = static_cast<int>(gen() % 121);
        bool all = true;
        for (int x = a; x < b; ++x) all = all && cells[x] >= 0;
        CHECK_EQ(m.covered(a, b), all);
    }
}

TEST(alignment_is_exact) {
    AddressSpace space(1, 4096);
    CHECK(space.allocate(1, 1, "a") == Addr(1));
    CHECK(space.allocate(1, 2, "b") == Addr(2));
    CHECK(space.allocate(1, 2, "c") == Addr(4));
    CHECK(space.allocate(1, 1, "d") == Addr(3));
    CHECK(space.allocate(8, 8, "e") == Addr(8));
    CHECK(space.allocate(3, 1, "f") == Addr(5));
    CHECK(space.allocate(16, 16, "g") == Addr(16));
    CHECK(space.allocate(4064, 32, "h") == Addr(32));
    CHECK(space.allocate(1, 1, "i") == std::nullopt);
    CHECK_EQ(space.used(), std::int64_t(4095));
    AddressSpace tight(64, 128);
    CHECK(tight.allocate(64, 64, "all") == Addr(64));
    CHECK(tight.allocate(1, 1, "none") == std::nullopt);
    AddressSpace odd(65, 128);
    CHECK(odd.allocate(64, 64, "no") == std::nullopt);
    CHECK(odd.allocate(63, 1, "yes") == Addr(65));
    AddressSpace empty(7, 7);
    CHECK(empty.allocate(1, 1, "x") == std::nullopt);
}

TEST(requests_near_the_top_of_the_range) {
    AddressSpace high(kMax - 100, kMax);
    CHECK(high.allocate(64, 64, "no aligned address") == std::nullopt);
    CHECK(high.allocate(101, 1, "one too many") == std::nullopt);
    CHECK(high.allocate(kMax, 1, "huge") == std::nullopt);
    CHECK(high.allocate(8, std::int64_t(1) << 62, "huge alignment") == std::nullopt);
    CHECK_EQ(high.live(), std::size_t(0));
    CHECK(high.allocate(100, 1, "fits") == Addr(kMax - 100));
    CHECK(high.allocate(1, 1, "full") == std::nullopt);
    CHECK(*high.tag_at(kMax - 1) == "fits");
    AddressSpace small(0, 1000);
    CHECK(small.allocate(kMax, 1, "huge") == std::nullopt);
    CHECK(small.allocate(kMax - 5, 8, "huge") == std::nullopt);
    CHECK(small.allocate(10, 1, "a") == Addr(0));
    CHECK(small.allocate(kMax - 3, 1, "huge") == std::nullopt);
    CHECK(small.allocate(kMax, std::int64_t(1) << 62, "huge") == std::nullopt);
    CHECK(small.allocate(1, std::int64_t(1) << 62, "far") == std::nullopt);
    CHECK_EQ(small.used(), std::int64_t(10));
    AddressSpace whole(0, kMax);
    CHECK(whole.allocate(kMax, 1, "everything") == Addr(0));
    CHECK(whole.allocate(1, 1, "nothing left") == std::nullopt);
    CHECK(whole.free(0));
    CHECK(whole.allocate(16, std::int64_t(1) << 62, "far") == Addr(0));
    CHECK(whole.allocate(16, std::int64_t(1) << 62, "far") == Addr(std::int64_t(1) << 62));
    CHECK(whole.allocate(16, std::int64_t(1) << 62, "far") == std::nullopt);
}

TEST(free_needs_the_start_of_a_block) {
    AddressSpace space(0, 1000);
    std::int64_t a = *space.allocate(100, 1, "a");
    std::int64_t b = *space.allocate(100, 1, "b");
    CHECK(!space.free(a + 1));
    CHECK(!space.free(a + 99));
    CHECK(!space.free(b + 50));
    CHECK(!space.free(500));
    CHECK(!space.free(-1));
    CHECK(!space.free(1000));
    CHECK_EQ(space.live(), std::size_t(2));
    CHECK_EQ(space.used(), std::int64_t(200));
    CHECK(*space.tag_at(a + 50) == "a");
    CHECK(space.free(b));
    CHECK(!space.free(b));
    CHECK(space.free(a));
    CHECK(space.tags().empty());
    CHECK_EQ(space.used(), std::int64_t(0));
}

TEST(neighbours_with_the_same_tag_are_independent) {
    AddressSpace space(0, 1000);
    std::int64_t a = *space.allocate(100, 1, "cache");
    std::int64_t b = *space.allocate(100, 1, "cache");
    std::int64_t c = *space.allocate(100, 1, "cache");
    CHECK_EQ(space.tags().segment_count(), std::size_t(1));
    CHECK(space.free(b));
    CHECK(*space.tag_at(a) == "cache");
    CHECK(*space.tag_at(a + 99) == "cache");
    CHECK(space.tag_at(b) == nullptr);
    CHECK(space.tag_at(b + 99) == nullptr);
    CHECK(*space.tag_at(c) == "cache");
    CHECK_EQ(space.tags().segment_count(), std::size_t(2));
    CHECK_EQ(space.used(), std::int64_t(200));
    CHECK(space.allocate(100, 1, "cache") == Addr(b));
    CHECK(space.free(a));
    CHECK(space.tags().segments() == (Segs{{100, 300, "cache"}}));
    CHECK(space.free(c));
    CHECK(space.tags().segments() == (Segs{{100, 200, "cache"}}));
    CHECK(space.allocate(50, 1, "cache") == Addr(0));
    CHECK(space.allocate(50, 1, "other") == Addr(50));
    CHECK(space.free(0));
    CHECK(*space.tag_at(50) == "other");
    CHECK(*space.tag_at(100) == "cache");
}

TEST(first_fit_skips_gaps_that_are_too_small) {
    AddressSpace space(0, 400);
    std::vector<std::int64_t> blocks;
    for (int i = 0; i < 10; ++i) blocks.push_back(*space.allocate(40, 1, "b" + std::to_string(i)));
    CHECK(space.free(blocks[1]));
    CHECK(space.free(blocks[4]));
    CHECK(space.free(blocks[5]));
    CHECK(space.free(blocks[8]));
    CHECK(space.allocate(41, 1, "wide") == Addr(160));
    CHECK(space.allocate(41, 64, "aligned") == std::nullopt);
    CHECK(space.allocate(30, 64, "aligned") == Addr(320));
    CHECK(space.allocate(39, 1, "rest") == Addr(40));
    CHECK(space.allocate(1, 1, "one") == Addr(79));
    CHECK(space.allocate(1, 1, "two") == Addr(201));
    CHECK(space.allocate(38, 2, "three") == Addr(202));
    CHECK(space.allocate(1, 1, "four") == Addr(350));
    CHECK_EQ(space.live(), std::size_t(13));
}

TEST(random_allocation_matches_a_model) {
    std::mt19937 gen(445566);
    AddressSpace space(3, 2003);
    std::map<std::int64_t, std::int64_t> model;
    std::int64_t used = 0;
    for (int step = 0; step < 3000; ++step) {
        if (model.empty() || gen() % 3 != 0) {
            std::int64_t size = 1 + static_cast<std::int64_t>(gen() % 90);
            std::int64_t align = std::int64_t(1) << (gen() % 6);
            Addr want;
            std::int64_t cursor = 3;
            auto it = model.begin();
            for (;;) {
                std::int64_t end = it == model.end() ? 2003 : it->first;
                std::int64_t start = (cursor + align - 1) / align * align;
                if (start + size <= end) { want = start; break; }
                if (it == model.end()) break;
                cursor = it->first + it->second;
                ++it;
            }
            Addr got = space.allocate(size, align, gen() % 2 ? "x" : "y");
            CHECK(got == want);
            if (want) { model[*want] = size; used += size; }
        } else {
            auto it = model.begin();
            std::advance(it, static_cast<long>(gen() % model.size()));
            CHECK(!space.free(it->first + it->second) || model.count(it->first + it->second) == 1);
            if (model.count(it->first + it->second) == 1) { used -= model[it->first + it->second]; model.erase(it->first + it->second); }
            CHECK(space.free(it->first));
            used -= it->second;
            model.erase(it);
        }
        CHECK_EQ(space.used(), used);
        CHECK_EQ(space.live(), model.size());
        std::int64_t probe = static_cast<std::int64_t>(gen() % 2010);
        auto it = model.upper_bound(probe);
        bool inside = it != model.begin() && probe < std::prev(it)->first + std::prev(it)->second;
        CHECK_EQ(space.tag_at(probe) != nullptr, inside);
    }
}

TEST_MAIN

