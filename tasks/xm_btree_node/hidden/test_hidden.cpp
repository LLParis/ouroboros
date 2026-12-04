#include <algorithm>
#include <climits>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "btree_map.hpp"
#include "mini_test.hpp"

using Node = BTreeMap::Node;

static std::string val(int k) { return "value-" + std::to_string(k) + "-padded-out-to-live-on-the-heap"; }

static std::vector<int> range(int lo, int hi, int step = 1) {
    std::vector<int> out;
    for (int k = lo; k < hi; k += step) out.push_back(k);
    return out;
}

static std::vector<std::pair<int, std::string>> pairs_of(const BTreeMap& m) {
    std::vector<std::pair<int, std::string>> out;
    std::size_t guard = 0;
    for (auto it = m.begin(); it != m.end() && guard <= m.size(); ++it, ++guard) out.emplace_back(it.key(), it.value());
    return out;
}

static void walk(const Node* n, int depth, int& leaf_depth, long lo, long hi, bool is_root,
                 std::vector<const Node*>& leaves, std::size_t& nodes, std::size_t& keys) {
    CHECK(n != nullptr);
    ++nodes;
    CHECK(n->count <= BTreeMap::kMaxKeys);
    if (is_root) {
        CHECK(n->count >= 1);
    } else {
        CHECK(n->count >= BTreeMap::kMinKeys);
    }
    for (int i = 0; i < n->count; ++i) {
        CHECK(n->keys[i] >= lo && n->keys[i] < hi);
        if (i > 0) CHECK(n->keys[i - 1] < n->keys[i]);
    }
    if (n->leaf) {
        if (leaf_depth < 0) leaf_depth = depth;
        CHECK_EQ(depth, leaf_depth);
        leaves.push_back(n);
        keys += static_cast<std::size_t>(n->count);
        return;
    }
    for (int i = 0; i <= n->count; ++i) {
        const long clo = i == 0 ? lo : n->keys[i - 1];
        const long chi = i == n->count ? hi : n->keys[i];
        walk(n->children[i], depth + 1, leaf_depth, clo, chi, false, leaves, nodes, keys);
    }
}

static void validate(const BTreeMap& m) {
    const Node* r = m.root();
    if (r == nullptr) {
        CHECK_EQ(m.size(), std::size_t(0));
        CHECK_EQ(m.height(), 0);
        CHECK_EQ(m.node_count(), std::size_t(0));
        CHECK(m.begin() == m.end());
        return;
    }
    int leaf_depth = -1;
    std::vector<const Node*> leaves;
    std::size_t nodes = 0, keys = 0;
    walk(r, 1, leaf_depth, LONG_MIN, LONG_MAX, true, leaves, nodes, keys);
    CHECK_EQ(m.height(), leaf_depth);
    CHECK_EQ(m.node_count(), nodes);
    CHECK_EQ(m.size(), keys);
    for (std::size_t i = 0; i < leaves.size(); ++i) {
        CHECK(leaves[i]->next == (i + 1 < leaves.size() ? leaves[i + 1] : nullptr));
    }
}

static void same_as(const BTreeMap& m, const std::map<int, std::string>& model) {
    CHECK_EQ(m.size(), model.size());
    auto got = pairs_of(m);
    CHECK_EQ(got.size(), model.size());
    auto it = model.begin();
    for (const auto& p : got) {
        CHECK_EQ(p.first, it->first);
        CHECK_EQ(p.second, it->second);
        ++it;
    }
}

TEST(the_shape_holds_after_every_insert) {
    std::vector<int> ks = range(0, 600);
    std::shuffle(ks.begin(), ks.end(), std::mt19937(5));
    BTreeMap m;
    for (int k : ks) {
        CHECK(m.insert(k, val(k)));
        validate(m);
    }
    CHECK(m.height() >= 4);
    for (int k : ks) CHECK(!m.insert(k, "dup"));
    validate(m);
}

TEST(erasing_from_a_full_leaf) {
    BTreeMap m;
    for (int k : range(1, 6)) m.insert(k, val(k));
    CHECK_EQ(m.height(), 1);
    CHECK_EQ(m.root()->count, BTreeMap::kMaxKeys);
    CHECK(m.erase(3));
    CHECK(m.erase(1));
    validate(m);
    CHECK_EQ(*m.find(5), val(5));
    CHECK_EQ(*m.find(2), val(2));
    CHECK(m.find(3) == nullptr);
    BTreeMap big;
    for (int k : range(0, 50)) big.insert(k * 10, val(k));
    for (int k : range(1, 4)) big.insert(k, val(k));
    validate(big);
    CHECK(big.erase(2));
    validate(big);
}

TEST(the_shape_holds_after_every_erase) {
    BTreeMap m;
    std::map<int, std::string> model;
    for (int k : range(0, 700)) {
        m.insert(k, val(k));
        model[k] = val(k);
    }
    std::vector<int> ks = range(0, 700);
    std::shuffle(ks.begin(), ks.end(), std::mt19937(8));
    for (std::size_t i = 0; i < ks.size(); ++i) {
        CHECK(m.erase(ks[i]));
        model.erase(ks[i]);
        validate(m);
        if (i % 50 == 0) same_as(m, model);
    }
    CHECK(m.root() == nullptr);
}

TEST(every_remaining_key_is_found_after_each_erase) {
    for (unsigned seed = 1; seed <= 4; ++seed) {
        std::mt19937 gen(seed);
        BTreeMap m;
        std::vector<int> ks = range(0, 160);
        std::shuffle(ks.begin(), ks.end(), gen);
        for (int k : ks) m.insert(k, val(k));
        std::shuffle(ks.begin(), ks.end(), gen);
        for (std::size_t i = 0; i < ks.size(); ++i) {
            m.erase(ks[i]);
            for (std::size_t j = i + 1; j < ks.size(); ++j) {
                const std::string* v = m.find(ks[j]);
                CHECK(v != nullptr);
                CHECK_EQ(*v, val(ks[j]));
            }
        }
        CHECK(m.empty());
    }
}

TEST(erasing_everything_frees_every_node) {
    {
        BTreeMap m;
        for (int k : range(0, 300)) m.insert(k, val(k));
        for (int k : range(0, 300)) m.erase(299 - k);
        CHECK(m.empty());
        CHECK(m.root() == nullptr);
        CHECK_EQ(m.height(), 0);
        CHECK_EQ(m.node_count(), std::size_t(0));
        CHECK_EQ(BTreeMap::live_nodes(), 0L);
        CHECK(m.begin() == m.end());
        CHECK(m.insert(4, val(4)));
        CHECK_EQ(m.node_count(), std::size_t(1));
        CHECK(m.erase(4));
        CHECK(m.root() == nullptr);
        CHECK_EQ(BTreeMap::live_nodes(), 0L);
    }
    CHECK_EQ(BTreeMap::live_nodes(), 0L);
}

TEST(the_tree_gets_shorter_as_keys_go) {
    BTreeMap m;
    for (int k : range(0, 500)) m.insert(k, val(k));
    const int tall = m.height();
    CHECK(tall >= 4);
    for (int k : range(0, 497)) m.erase(k);
    validate(m);
    CHECK_EQ(m.height(), 1);
    CHECK_EQ(m.node_count(), std::size_t(1));
    CHECK_EQ(BTreeMap::live_nodes(), 1L);
    CHECK_EQ(*m.find(498), val(498));
}

TEST(deep_trees_survive_random_erases) {
    std::mt19937 gen(99);
    BTreeMap m;
    std::map<int, std::string> model;
    for (int i = 0; i < 3000; ++i) {
        const int k = static_cast<int>(gen() % 100000);
        m.insert(k, val(k));
        model.emplace(k, val(k));
    }
    CHECK(m.height() >= 5);
    std::vector<int> ks;
    for (const auto& p : model) ks.push_back(p.first);
    std::shuffle(ks.begin(), ks.end(), gen);
    for (std::size_t i = 0; i < ks.size(); ++i) {
        CHECK(m.erase(ks[i]));
        model.erase(ks[i]);
        if (i % 97 == 0) {
            validate(m);
            same_as(m, model);
        }
    }
    validate(m);
    CHECK(m.empty());
}

TEST(insert_may_copy_a_value_stored_in_the_map) {
    BTreeMap m;
    for (int k : {10, 20, 30, 40}) m.insert(k, val(k));
    CHECK(m.insert(15, *m.find(20)));
    CHECK_EQ(*m.find(15), val(20));
    CHECK_EQ(*m.find(20), val(20));
    CHECK(m.insert(25, *m.find(40)));
    CHECK_EQ(*m.find(25), val(40));
    for (int k : range(41, 60)) CHECK(m.insert(k, *m.find(k - 1)));
    CHECK_EQ(*m.find(59), val(40));
    CHECK(m.insert(1, *m.find(10)));
    CHECK_EQ(*m.find(1), val(10));
    validate(m);
}

TEST(a_copy_is_deep_and_independent) {
    auto* orig = new BTreeMap;
    for (int k : range(0, 250)) orig->insert((k * 37) % 251, val(k));
    const auto before = pairs_of(*orig);
    BTreeMap copy(*orig);
    validate(copy);
    CHECK_EQ(copy.height(), orig->height());
    CHECK_EQ(copy.node_count(), orig->node_count());
    CHECK(pairs_of(copy) == before);
    for (int k : range(0, 100)) copy.erase(k);
    CHECK(pairs_of(*orig) == before);
    copy.insert(1000, "new");
    CHECK(!orig->contains(1000));
    delete orig;
    validate(copy);
    CHECK_EQ(copy.size(), std::size_t(151));
    CHECK_EQ(pairs_of(copy).back().first, 1000);
}

TEST(copy_assignment_replaces_and_survives_self_assignment) {
    {
        BTreeMap a, b;
        for (int k : range(0, 80)) a.insert(k, val(k));
        for (int k : range(500, 700)) b.insert(k, val(k));
        b = a;
        validate(b);
        CHECK(pairs_of(b) == pairs_of(a));
        CHECK_EQ(BTreeMap::live_nodes(), static_cast<long>(a.node_count() + b.node_count()));
        BTreeMap& self = b;
        b = self;
        validate(b);
        CHECK(pairs_of(b) == pairs_of(a));
        a.clear();
        validate(b);
        CHECK_EQ(b.size(), std::size_t(80));
    }
    CHECK_EQ(BTreeMap::live_nodes(), 0L);
}

TEST(moves_hand_over_the_nodes) {
    {
        BTreeMap a;
        for (int k : range(0, 90)) a.insert(k, val(k));
        const std::size_t nodes = a.node_count();
        BTreeMap b(std::move(a));
        CHECK(a.empty());
        CHECK(a.root() == nullptr);
        CHECK_EQ(a.node_count(), std::size_t(0));
        CHECK_EQ(b.node_count(), nodes);
        validate(b);
        BTreeMap c;
        for (int k : range(1000, 1200)) c.insert(k, val(k));
        c = std::move(b);
        CHECK_EQ(BTreeMap::live_nodes(), static_cast<long>(nodes));
        CHECK(b.empty());
        validate(c);
        CHECK_EQ(c.size(), std::size_t(90));
        BTreeMap& self = c;
        c = std::move(self);
        CHECK_EQ(c.size(), std::size_t(90));
        validate(c);
        a.insert(1, val(1));
        b.insert(2, val(2));
        validate(a);
        validate(b);
    }
    CHECK_EQ(BTreeMap::live_nodes(), 0L);
}

TEST(lower_bound_and_iteration_after_mixed_updates) {
    std::mt19937 gen(31);
    BTreeMap m;
    std::map<int, std::string> model;
    for (int step = 0; step < 4000; ++step) {
        const int k = static_cast<int>(gen() % 500);
        if (gen() % 3 == 0) {
            CHECK_EQ(m.erase(k), model.erase(k) == 1);
        } else {
            CHECK_EQ(m.insert(k, val(k)), model.emplace(k, val(k)).second);
        }
        if (step % 25 == 0) {
            const int q = static_cast<int>(gen() % 520) - 10;
            auto want = model.lower_bound(q);
            auto got = m.lower_bound(q);
            if (want == model.end()) {
                CHECK(got == m.end());
            } else {
                CHECK(!(got == m.end()));
                CHECK_EQ(got.key(), want->first);
                CHECK_EQ(got.value(), want->second);
            }
        }
        if (step % 200 == 0) same_as(m, model);
    }
    same_as(m, model);
    validate(m);
}

TEST(random_operations_match_a_model) {
    std::mt19937 gen(2024);
    {
        BTreeMap m;
        std::map<int, std::string> model;
        for (int step = 0; step < 6000; ++step) {
            const int k = static_cast<int>(gen() % 300);
            const unsigned op = gen() % 20;
            if (op < 9) {
                const std::string v = val(k) + "#" + std::to_string(step);
                CHECK_EQ(m.insert(k, v), model.emplace(k, v).second);
            } else if (op < 17) {
                CHECK_EQ(m.erase(k), model.erase(k) == 1);
            } else if (op < 19) {
                auto want = model.find(k);
                const std::string* got = m.find(k);
                CHECK((got == nullptr) == (want == model.end()));
                if (got) CHECK_EQ(*got, want->second);
            } else if (step % 7 == 0) {
                m.clear();
                model.clear();
            }
            validate(m);
            CHECK_EQ(BTreeMap::live_nodes(), static_cast<long>(m.node_count()));
        }
        same_as(m, model);
    }
    CHECK_EQ(BTreeMap::live_nodes(), 0L);
}

TEST(values_follow_their_keys_through_rebalancing) {
    BTreeMap m;
    for (int k : range(0, 400)) m.insert(k, std::string(30 + k % 17, static_cast<char>('a' + k % 26)));
    for (int k : range(0, 400, 3)) m.erase(k);
    for (int k : range(0, 400, 5)) m.erase(k);
    for (int k : range(0, 400, 3)) m.insert(k, std::string(30 + k % 17, static_cast<char>('a' + k % 26)));
    for (int k : range(0, 400)) {
        const std::string* v = m.find(k);
        if (k % 5 == 0 && k % 3 != 0) {
            CHECK(v == nullptr);
        } else {
            CHECK(v != nullptr);
            CHECK_EQ(*v, std::string(30 + k % 17, static_cast<char>('a' + k % 26)));
        }
    }
    validate(m);
}

TEST_MAIN
