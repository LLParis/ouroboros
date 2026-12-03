#include <cstdint>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "fenwick.hpp"
#include "mini_test.hpp"

using Values = std::vector<std::int64_t>;

template <typename F>
static bool throws_out_of_range(F&& call) {
    try {
        call();
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

TEST(ranges_that_start_at_position_zero) {
    Fenwick f(6);
    for (std::size_t i = 0; i < 6; ++i) f.add(i, static_cast<std::int64_t>(i + 1));
    CHECK_EQ(f.range_sum(0, 6), std::int64_t(21));
    CHECK_EQ(f.range_sum(0, 1), std::int64_t(1));
    CHECK_EQ(f.range_sum(0, 3), std::int64_t(6));
    CHECK_EQ(f.range_sum(0, 0), std::int64_t(0));
    CHECK_EQ(f.range_sum(6, 6), std::int64_t(0));
    CHECK_EQ(f.at(0), std::int64_t(1));
    f.assign(0, 10);
    CHECK_EQ(f.at(0), std::int64_t(10));
    CHECK_EQ(f.range_sum(0, 2), std::int64_t(12));
    CHECK_EQ(f.at(5), std::int64_t(6));
}

TEST(building_matches_adding_for_every_size) {
    for (std::size_t n = 0; n <= 40; ++n) {
        Values values(n);
        for (std::size_t i = 0; i < n; ++i) values[i] = static_cast<std::int64_t>(i * i % 11) - 3;
        Fenwick built(values), added(n);
        for (std::size_t i = 0; i < n; ++i) added.add(i, values[i]);
        CHECK_EQ(built.size(), n);
        std::int64_t running = 0;
        for (std::size_t count = 0; count <= n; ++count) {
            CHECK_EQ(built.prefix_sum(count), running);
            CHECK_EQ(added.prefix_sum(count), running);
            if (count < n) {
                CHECK_EQ(built.at(count), values[count]);
                running += values[count];
            }
        }
    }
}

TEST(sums_beyond_32_bits_are_exact) {
    const std::int64_t big = 2000000000000000000LL;
    Fenwick f(4);
    for (std::size_t i = 0; i < 4; ++i) f.add(i, big);
    CHECK_EQ(f.prefix_sum(4), 4 * big);
    CHECK_EQ(f.range_sum(1, 3), 2 * big);
    CHECK_EQ(f.at(2), big);
    CHECK_EQ(f.lower_bound(big + 1), std::size_t(1));
    CHECK_EQ(f.lower_bound(4 * big), std::size_t(3));
    f.add(0, -3 * (big / 2));
    CHECK_EQ(f.at(0), -(big / 2));
    Fenwick g(Values{3000000000LL, 3000000000LL, -5000000000LL});
    CHECK_EQ(g.prefix_sum(2), std::int64_t(6000000000LL));
    CHECK_EQ(g.prefix_sum(3), std::int64_t(1000000000LL));
    g.assign(1, 7000000000LL);
    CHECK_EQ(g.range_sum(1, 3), std::int64_t(2000000000LL));
}

TEST(index_checks_throw_and_change_nothing) {
    Fenwick f(8);
    f.add(3, 5);
    CHECK(throws_out_of_range([&] { f.add(8, 1); }));
    CHECK(throws_out_of_range([&] { f.add(SIZE_MAX, 1); }));
    CHECK(throws_out_of_range([&] { f.assign(8, 1); }));
    CHECK(throws_out_of_range([&] { f.at(8); }));
    CHECK(throws_out_of_range([&] { f.prefix_sum(9); }));
    CHECK(throws_out_of_range([&] { f.range_sum(3, 9); }));
    CHECK(throws_out_of_range([&] { f.range_sum(9, 9); }));
    CHECK(throws_out_of_range([&] { f.range_sum(5, 4); }));
    CHECK(!throws_out_of_range([&] { f.range_sum(8, 8); }));
    CHECK(!throws_out_of_range([&] { f.prefix_sum(8); }));
    CHECK_EQ(f.prefix_sum(8), std::int64_t(5));
    CHECK_EQ(f.at(3), std::int64_t(5));
}

TEST(lower_bound_when_the_total_falls_short) {
    for (std::size_t n : {1, 2, 3, 4, 7, 8, 10, 16, 31, 32}) {
        Fenwick f(Values(n, 1));
        std::int64_t total = static_cast<std::int64_t>(n);
        CHECK_EQ(f.lower_bound(1), std::size_t(0));
        CHECK_EQ(f.lower_bound(total), n - 1);
        CHECK_EQ(f.lower_bound(total + 1), n);
        CHECK_EQ(f.lower_bound(total + 1000), n);
        CHECK_EQ(f.lower_bound(0), std::size_t(0));
        CHECK_EQ(f.lower_bound(-5), std::size_t(0));
    }
}

TEST(lower_bound_skips_zero_counters) {
    Fenwick f(Values{0, 0, 5, 0, 0, 0, 3, 0});
    CHECK_EQ(f.lower_bound(1), std::size_t(2));
    CHECK_EQ(f.lower_bound(5), std::size_t(2));
    CHECK_EQ(f.lower_bound(6), std::size_t(6));
    CHECK_EQ(f.lower_bound(8), std::size_t(6));
    CHECK_EQ(f.lower_bound(9), std::size_t(8));
}

TEST(an_empty_tree_is_valid) {
    Fenwick f(0), g(Values{});
    CHECK_EQ(f.size(), std::size_t(0));
    CHECK_EQ(g.size(), std::size_t(0));
    CHECK_EQ(f.prefix_sum(0), std::int64_t(0));
    CHECK_EQ(g.range_sum(0, 0), std::int64_t(0));
    CHECK_EQ(f.lower_bound(1), std::size_t(0));
    CHECK_EQ(g.lower_bound(0), std::size_t(0));
    CHECK(throws_out_of_range([&] { f.add(0, 1); }));
    CHECK(throws_out_of_range([&] { g.at(0); }));
    CHECK(throws_out_of_range([&] { f.prefix_sum(1); }));
}

TEST(random_operations_match_a_plain_array) {
    std::mt19937_64 gen(77);
    for (std::size_t n : {1, 2, 3, 8, 13, 64, 100}) {
        Values model(n);
        for (std::int64_t& v : model) v = static_cast<std::int64_t>(gen() % 50);
        Fenwick f(model);
        for (int step = 0; step < 1500; ++step) {
            std::size_t pos = gen() % n;
            unsigned op = gen() % 4;
            if (op == 0) {
                std::int64_t d = static_cast<std::int64_t>(gen() % 1000);
                f.add(pos, d);
                model[pos] += d;
            } else if (op == 1) {
                std::int64_t v = static_cast<std::int64_t>(gen() % 5000000000ULL);
                f.assign(pos, v);
                model[pos] = v;
            } else if (op == 2) {
                std::int64_t d = -static_cast<std::int64_t>(gen() % static_cast<std::uint64_t>(model[pos] + 1));
                f.add(pos, d);
                model[pos] += d;
            }
            std::size_t lo = gen() % (n + 1), hi = gen() % (n + 1);
            if (lo > hi) std::swap(lo, hi);
            std::int64_t head = 0, inside = 0, total = 0;
            for (std::size_t i = 0; i < n; ++i) {
                if (i < hi) head += model[i];
                if (lo <= i && i < hi) inside += model[i];
                total += model[i];
            }
            CHECK_EQ(f.prefix_sum(hi), head);
            CHECK_EQ(f.range_sum(lo, hi), inside);
            CHECK_EQ(f.at(pos), model[pos]);
            std::int64_t target = static_cast<std::int64_t>(gen() % static_cast<std::uint64_t>(total + 3));
            std::size_t p = 0;
            std::int64_t running = 0;
            while (p < n && running + model[p] < target) running += model[p++];
            CHECK_EQ(f.lower_bound(target), p);
        }
    }
}

TEST_MAIN
