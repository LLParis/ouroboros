#include <algorithm>
#include <climits>
#include <random>
#include <vector>

#include "interval_set.hpp"
#include "mini_test.hpp"

using Ranges = std::vector<IntervalSet::Range>;

TEST(touching_ranges_merge_either_way) {
    IntervalSet a, b;
    a.add(1, 3);
    a.add(3, 5);
    b.add(3, 5);
    b.add(1, 3);
    CHECK(a.ranges() == (Ranges{{1, 5}}));
    CHECK(b.ranges() == (Ranges{{1, 5}}));
    IntervalSet c;
    c.add(0, 2);
    c.add(4, 6);
    c.add(2, 4);
    CHECK(c.ranges() == (Ranges{{0, 6}}));
}

TEST(empty_ranges_change_nothing) {
    IntervalSet s;
    s.add(5, 5);
    s.add(7, 3);
    CHECK(s.ranges().empty());
    s.add(0, 10);
    s.remove(4, 4);
    s.remove(9, 2);
    CHECK(s.ranges() == (Ranges{{0, 10}}));
}

TEST(extreme_bounds) {
    IntervalSet s;
    s.add(LLONG_MIN, LLONG_MAX);
    CHECK_EQ(s.count(), ULLONG_MAX);
    CHECK(s.contains(LLONG_MIN));
    CHECK(!s.contains(LLONG_MAX));
    s.remove(0, 1);
    CHECK_EQ(s.count(), ULLONG_MAX - 1);
    CHECK_EQ(*s.next_at_or_after(0), 1LL);
    IntervalSet g = s.gaps(LLONG_MIN, LLONG_MAX);
    CHECK(g.ranges() == (Ranges{{0, 1}}));
    IntervalSet t;
    t.add(-5, LLONG_MAX);
    t.add(LLONG_MIN, -4);
    CHECK_EQ(t.count(), ULLONG_MAX);
}

TEST(gaps_inside_a_window) {
    IntervalSet s;
    s.add(0, 5);
    s.add(10, 15);
    s.add(20, 25);
    CHECK(s.gaps(3, 22).ranges() == (Ranges{{5, 10}, {15, 20}}));
    CHECK(s.gaps(-10, 0).ranges() == (Ranges{{-10, 0}}));
    CHECK(s.gaps(11, 14).ranges().empty());
}

static Ranges from_bits(const std::vector<bool>& bits) {
    Ranges out;
    for (std::size_t i = 0; i < bits.size(); ++i) {
        if (!bits[i]) continue;
        std::size_t j = i;
        while (j < bits.size() && bits[j]) ++j;
        out.push_back({static_cast<long long>(i), static_cast<long long>(j)});
        i = j;
    }
    return out;
}

TEST(matches_a_bitmap_under_random_load) {
    for (unsigned seed : {1u, 2u, 3u, 4u}) {
        std::mt19937 gen(seed);
        const long long n = 64 + 100 * seed;
        IntervalSet s;
        std::vector<bool> bits(n, false);
        for (int step = 0; step < 6000; ++step) {
            long long lo = gen() % n, len = gen() % (seed * 6) + (gen() % 7 == 0 ? 0 : 1);
            long long hi = std::min(n, lo + len);
            if (gen() % 9 == 0) std::swap(lo, hi);
            bool adding = gen() % 2 == 0;
            if (adding) s.add(lo, hi);
            else s.remove(lo, hi);
            for (long long x = lo; x < hi; ++x) bits[x] = adding;
            if (step % 7 == 0) {
                CHECK(s.ranges() == from_bits(bits));
                unsigned long long total = 0;
                for (bool b : bits) total += b;
                CHECK_EQ(s.count(), total);
                long long probe = gen() % n;
                CHECK_EQ(s.contains(probe), bool(bits[probe]));
                long long next = probe;
                while (next < n && !bits[next]) ++next;
                auto got = s.next_at_or_after(probe);
                CHECK_EQ(got.has_value(), next < n);
                if (got) CHECK_EQ(*got, next);
            }
        }
    }
}

TEST(adds_in_shuffled_order_merge_fully) {
    std::vector<long long> starts;
    for (long long i = 0; i < 500; ++i) starts.push_back(i * 4);
    std::shuffle(starts.begin(), starts.end(), std::mt19937(9));
    IntervalSet s;
    for (long long lo : starts) s.add(lo, lo + 4);
    CHECK(s.ranges() == (Ranges{{0, 2000}}));
}

TEST_MAIN
