#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "address_space.hpp"
#include "interval_map.hpp"
#include "mini_test.hpp"

using Seg = IntervalMap::Segment;
using Segs = std::vector<Seg>;

static std::string val(const char* name) { return std::string(name) + ": a value that is long enough to live on the heap"; }

TEST(assign_and_find) {
    IntervalMap m;
    CHECK(m.empty());
    m.assign(10, 20, val("a"));
    CHECK(m.find(9) == nullptr);
    CHECK(*m.find(10) == val("a"));
    CHECK(*m.find(19) == val("a"));
    CHECK(m.find(20) == nullptr);
    m.assign(30, 30, val("empty"));
    m.assign(40, 35, val("empty"));
    CHECK_EQ(m.segment_count(), std::size_t(1));
}

TEST(overwriting_the_middle_of_a_segment) {
    IntervalMap m;
    m.assign(0, 100, val("a"));
    m.assign(40, 60, val("b"));
    CHECK(m.segments() == (Segs{{0, 40, val("a")}, {40, 60, val("b")}, {60, 100, val("a")}}));
    CHECK(*m.find(99) == val("a"));
    CHECK(*m.find(59) == val("b"));
}

TEST(overwriting_across_segments) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(10, 20, val("b"));
    m.assign(20, 30, val("c"));
    m.assign(30, 40, val("d"));
    m.assign(5, 35, val("x"));
    CHECK(m.segments() == (Segs{{0, 5, val("a")}, {5, 35, val("x")}, {35, 40, val("d")}}));
}

TEST(erase_a_range) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(20, 30, val("b"));
    m.assign(40, 50, val("c"));
    m.assign(60, 70, val("d"));
    m.erase(5, 65);
    CHECK(m.segments() == (Segs{{0, 5, val("a")}, {65, 70, val("d")}}));
    m.erase(66, 68);
    CHECK_EQ(m.segment_count(), std::size_t(3));
    CHECK(m.find(67) == nullptr);
    CHECK(*m.find(68) == val("d"));
}

TEST(equal_neighbours_are_one_segment) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(10, 20, val("a"));
    CHECK(m.segments() == (Segs{{0, 20, val("a")}}));
    m.assign(20, 30, val("b"));
    m.assign(25, 40, val("b"));
    CHECK(m.segments() == (Segs{{0, 20, val("a")}, {20, 40, val("b")}}));
}

TEST(covered_ranges) {
    IntervalMap m;
    m.assign(0, 10, val("a"));
    m.assign(10, 20, val("b"));
    CHECK(m.covered(0, 20));
    CHECK(m.covered(5, 15));
    CHECK(m.covered(7, 7));
    CHECK(!m.covered(0, 21));
    CHECK(!m.covered(-1, 5));
    std::int64_t lo = 0, hi = 0;
    CHECK(m.bounds_at(12, lo, hi));
    CHECK_EQ(lo, std::int64_t(10));
    CHECK_EQ(hi, std::int64_t(20));
    CHECK(!m.bounds_at(20, lo, hi));
}

TEST(first_fit_allocation) {
    AddressSpace space(0, 1000);
    CHECK(space.allocate(100, 1, "boot") == std::optional<std::int64_t>(0));
    CHECK(space.allocate(50, 64, "heap") == std::optional<std::int64_t>(128));
    CHECK(space.allocate(28, 4, "pad") == std::optional<std::int64_t>(100));
    CHECK(space.allocate(64, 64, "page") == std::optional<std::int64_t>(192));
    CHECK(space.allocate(2000, 1, "huge") == std::nullopt);
    CHECK_EQ(space.used(), std::int64_t(242));
    CHECK_EQ(space.live(), std::size_t(4));
    CHECK(*space.tag_at(130) == "heap");
    CHECK(space.tag_at(180) == nullptr);
}

TEST(freed_blocks_are_reused) {
    AddressSpace space(16, 256);
    std::int64_t a = *space.allocate(32, 16, "a");
    std::int64_t b = *space.allocate(32, 16, "b");
    std::int64_t c = *space.allocate(32, 16, "c");
    CHECK_EQ(a, std::int64_t(16));
    CHECK_EQ(c, std::int64_t(80));
    CHECK(space.free(b));
    CHECK(!space.free(b));
    CHECK(space.tag_at(b) == nullptr);
    CHECK(*space.tag_at(a) == "a");
    CHECK(space.allocate(48, 16, "big") == std::optional<std::int64_t>(112));
    CHECK(space.allocate(32, 16, "again") == std::optional<std::int64_t>(48));
    CHECK_EQ(space.used(), std::int64_t(144));
}

TEST(bad_arguments_throw) {
    int threw = 0;
    try { AddressSpace bad(10, 5); } catch (const std::invalid_argument&) { ++threw; }
    try { AddressSpace bad(-1, 5); } catch (const std::invalid_argument&) { ++threw; }
    AddressSpace space(0, 100);
    try { space.allocate(0, 1, "x"); } catch (const std::invalid_argument&) { ++threw; }
    try { space.allocate(8, 3, "x"); } catch (const std::invalid_argument&) { ++threw; }
    try { space.allocate(8, 0, "x"); } catch (const std::invalid_argument&) { ++threw; }
    CHECK_EQ(threw, 5);
    CHECK_EQ(space.live(), std::size_t(0));
}

TEST_MAIN

