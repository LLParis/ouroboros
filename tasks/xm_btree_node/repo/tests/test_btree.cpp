#include <algorithm>
#include <random>
#include <string>
#include <vector>

#include "btree_map.hpp"
#include "mini_test.hpp"

static std::string val(int k) { return "value-" + std::to_string(k) + "-padded-out-to-live-on-the-heap"; }

static std::vector<int> keys_of(const BTreeMap& m) {
    std::vector<int> out;
    for (auto it = m.begin(); it != m.end(); ++it) out.push_back(it.key());
    return out;
}

static std::vector<int> range(int lo, int hi, int step = 1) {
    std::vector<int> out;
    for (int k = lo; k < hi; k += step) out.push_back(k);
    return out;
}

TEST(an_empty_map) {
    BTreeMap m;
    CHECK(m.empty());
    CHECK_EQ(m.size(), std::size_t(0));
    CHECK(m.find(3) == nullptr);
    CHECK(m.begin() == m.end());
    CHECK_EQ(m.height(), 0);
    CHECK(m.root() == nullptr);
    CHECK(!m.erase(3));
    CHECK(m.lower_bound(0) == m.end());
}

TEST(insert_and_find_a_few_keys) {
    BTreeMap m;
    CHECK(m.insert(5, val(5)));
    CHECK(m.insert(1, val(1)));
    CHECK(m.insert(3, val(3)));
    CHECK_EQ(m.size(), std::size_t(3));
    CHECK_EQ(*m.find(3), val(3));
    CHECK(m.find(2) == nullptr);
    CHECK(keys_of(m) == (std::vector<int>{1, 3, 5}));
    CHECK_EQ(m.height(), 1);
}

TEST(a_duplicate_insert_changes_nothing) {
    BTreeMap m;
    for (int k : range(0, 30)) m.insert(k, val(k));
    CHECK(!m.insert(7, "other"));
    CHECK_EQ(*m.find(7), val(7));
    CHECK_EQ(m.size(), std::size_t(30));
    *m.find(7) = "edited";
    CHECK_EQ(*m.find(7), std::string("edited"));
}

TEST(ascending_inserts_grow_the_tree) {
    BTreeMap m;
    for (int k : range(0, 300)) CHECK(m.insert(k, val(k)));
    CHECK_EQ(m.size(), std::size_t(300));
    CHECK(m.height() >= 3);
    for (int k : range(0, 300)) CHECK_EQ(*m.find(k), val(k));
    CHECK(keys_of(m) == range(0, 300));
}

TEST(shuffled_inserts_iterate_in_order) {
    std::vector<int> ks = range(0, 400);
    std::shuffle(ks.begin(), ks.end(), std::mt19937(11));
    BTreeMap m;
    for (int k : ks) m.insert(k, val(k));
    CHECK_EQ(m.size(), std::size_t(400));
    for (int k : ks) CHECK(m.contains(k));
    CHECK(keys_of(m) == range(0, 400));
    for (auto it = m.begin(); it != m.end(); ++it) CHECK_EQ(it.value(), val(it.key()));
}

TEST(lower_bound_finds_the_first_key_not_below) {
    BTreeMap m;
    for (int k : range(0, 200, 10)) m.insert(k, val(k));
    CHECK_EQ(m.lower_bound(-5).key(), 0);
    CHECK_EQ(m.lower_bound(10).key(), 10);
    CHECK_EQ(m.lower_bound(11).key(), 20);
    CHECK_EQ(m.lower_bound(185).key(), 190);
    CHECK(m.lower_bound(191) == m.end());
}

TEST(erase_from_a_small_map) {
    BTreeMap m;
    for (int k : {4, 8, 2, 6}) m.insert(k, val(k));
    CHECK(m.erase(8));
    CHECK(!m.erase(8));
    CHECK(m.erase(2));
    CHECK(keys_of(m) == (std::vector<int>{4, 6}));
    CHECK_EQ(m.size(), std::size_t(2));
    CHECK_EQ(*m.find(6), val(6));
}

TEST(erase_every_other_key_then_iterate) {
    BTreeMap m;
    for (int k : range(0, 120)) m.insert(k, val(k));
    for (int k : range(0, 120, 2)) CHECK(m.erase(k));
    CHECK_EQ(m.size(), std::size_t(60));
    CHECK(keys_of(m) == range(1, 120, 2));
    for (int k : range(1, 120, 2)) CHECK_EQ(*m.find(k), val(k));
    for (int k : range(0, 120, 2)) CHECK(m.find(k) == nullptr);
}

TEST(clear_frees_every_node) {
    {
        BTreeMap m;
        for (int k : range(0, 100)) m.insert(k * 7 % 101, val(k));
        CHECK(m.node_count() > 20);
        CHECK_EQ(BTreeMap::live_nodes(), static_cast<long>(m.node_count()));
        m.clear();
        CHECK_EQ(m.size(), std::size_t(0));
        CHECK_EQ(m.node_count(), std::size_t(0));
        CHECK(m.begin() == m.end());
        m.insert(1, val(1));
        CHECK_EQ(m.node_count(), std::size_t(1));
    }
    CHECK_EQ(BTreeMap::live_nodes(), 0L);
}

TEST_MAIN

