#include <random>
#include <vector>

#include "mini_test.hpp"
#include "weighted_dsu.hpp"

using Groups = std::vector<std::vector<std::size_t>>;

TEST(self_relations) {
    WeightedDsu u(3);
    CHECK(u.relate(1, 1, 0));
    CHECK(!u.relate(1, 1, 4));
    CHECK_EQ(*u.diff(1, 1), 0LL);
    CHECK_EQ(u.sets(), std::size_t(3));
}

TEST(rejected_fact_changes_nothing) {
    WeightedDsu u(5);
    u.relate(0, 1, 3);
    u.relate(2, 1, -4);
    u.relate(3, 4, 6);
    CHECK(!u.relate(0, 2, 1));
    CHECK_EQ(*u.diff(0, 2), 7LL);
    CHECK_EQ(u.sets(), std::size_t(2));
    CHECK_EQ(u.set_size(1), std::size_t(3));
}

TEST(groups_are_ordered_by_smallest_member) {
    WeightedDsu u(6);
    u.relate(3, 1, 0);
    u.relate(5, 0, 0);
    u.relate(4, 3, 0);
    CHECK(u.groups() == (Groups{{0, 5}, {1, 3, 4}, {2}}));
    WeightedDsu v(4);
    v.relate(3, 2, 1);
    v.relate(3, 0, 1);
    CHECK(v.groups() == (Groups{{0, 2, 3}, {1}}));
}

TEST(balanced_merges_build_deep_trees) {
    const std::size_t n = 1 << 12;
    WeightedDsu u(n);
    for (std::size_t step = 1; step < n; step *= 2)
        for (std::size_t i = 0; i + step < n; i += 2 * step) CHECK(u.relate(i + step, i, static_cast<long long>(step)));
    for (std::size_t i = n; i-- > 0;) CHECK_EQ(*u.diff(i, 0), static_cast<long long>(i));
    CHECK_EQ(*u.diff(5, 4000), -3995LL);
    CHECK_EQ(u.sets(), std::size_t(1));
}

TEST(long_chain) {
    const std::size_t n = 100000;
    WeightedDsu u(n);
    for (std::size_t i = 0; i + 1 < n; ++i) u.relate(i, i + 1, 1);
    CHECK_EQ(*u.diff(0, n - 1), static_cast<long long>(n - 1));
    CHECK_EQ(*u.diff(n - 1, 77), -static_cast<long long>(n - 78));
}

// Reference: explicit values, relabelled on every merge.
TEST(matches_explicit_values_under_random_load) {
    for (unsigned seed : {1u, 2u, 3u}) {
        std::mt19937 gen(seed);
        const std::size_t n = 40 * seed;
        WeightedDsu u(n);
        std::vector<std::size_t> label(n);
        std::vector<long long> value(n, 0);
        for (std::size_t i = 0; i < n; ++i) label[i] = i;
        for (int step = 0; step < 20000; ++step) {
            std::size_t a = gen() % n, b = gen() % n;
            long long d = static_cast<long long>(gen() % 21) - 10;
            if (gen() % 3 == 0) {
                bool same = label[a] == label[b];
                auto got = u.diff(a, b);
                CHECK_EQ(got.has_value(), same);
                if (same) CHECK_EQ(*got, value[a] - value[b]);
                continue;
            }
            if (label[a] == label[b]) {
                if (gen() % 2) d = value[a] - value[b];
                CHECK_EQ(u.relate(a, b, d), value[a] - value[b] == d);
            } else {
                CHECK(u.relate(a, b, d));
                long long shift = value[a] - d - value[b];
                std::size_t old = label[b];
                for (std::size_t j = 0; j < n; ++j)
                    if (label[j] == old) { label[j] = label[a]; value[j] += shift; }
            }
            if (step % 500 == 0) {
                Groups want;
                std::vector<bool> seen(n, false);
                for (std::size_t i = 0; i < n; ++i) {
                    if (seen[i]) continue;
                    want.emplace_back();
                    for (std::size_t j = i; j < n; ++j)
                        if (label[j] == label[i]) { seen[j] = true; want.back().push_back(j); }
                }
                CHECK(u.groups() == want);
                CHECK_EQ(u.sets(), want.size());
            }
        }
    }
}

TEST_MAIN
