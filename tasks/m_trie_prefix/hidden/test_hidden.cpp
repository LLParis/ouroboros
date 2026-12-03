#include <random>
#include <set>
#include <string>
#include <vector>

#include "byte_trie.hpp"
#include "mini_test.hpp"

using Words = std::vector<std::string>;

TEST(storing_a_key_twice_changes_nothing) {
    ByteTrie t;
    CHECK(t.insert("tea"));
    CHECK(!t.insert("tea"));
    CHECK(t.insert("team"));
    CHECK(!t.insert("team"));
    CHECK(!t.insert("tea"));
    CHECK_EQ(t.size(), std::size_t(2));
    CHECK_EQ(t.count_prefix("te"), std::size_t(2));
    CHECK_EQ(t.count_prefix("team"), std::size_t(1));
    CHECK(t.erase("tea"));
    CHECK_EQ(t.node_count(), std::size_t(4));
    CHECK(t.erase("team"));
    CHECK_EQ(t.node_count(), std::size_t(0));
    CHECK_EQ(t.size(), std::size_t(0));
}

TEST(erasing_a_prefix_that_is_not_a_key) {
    ByteTrie t;
    t.insert("cart");
    CHECK(!t.erase("car"));
    CHECK(!t.erase(""));
    CHECK(t.contains("cart"));
    CHECK_EQ(t.count_prefix("car"), std::size_t(1));
    CHECK_EQ(t.node_count(), std::size_t(4));
}

TEST(the_empty_key_is_a_key) {
    ByteTrie t;
    CHECK(!t.contains(""));
    CHECK(t.insert(""));
    CHECK(!t.insert(""));
    CHECK(t.contains(""));
    CHECK_EQ(t.size(), std::size_t(1));
    CHECK_EQ(t.node_count(), std::size_t(0));
    CHECK_EQ(t.count_prefix(""), std::size_t(1));
    t.insert("a");
    CHECK(t.keys_with_prefix("") == (Words{"", "a"}));
    CHECK(t.erase(""));
    CHECK(!t.contains(""));
    CHECK(!t.erase(""));
    CHECK_EQ(t.size(), std::size_t(1));
}

TEST(bytes_sort_as_unsigned_values) {
    ByteTrie t;
    const std::string with_nul("a\0b", 3);
    for (const std::string& w : {std::string("a\x80"), std::string("az"), std::string("a"), std::string("\xff"),
                                 std::string("a\x7f"), with_nul})
        CHECK(t.insert(w));
    CHECK(t.contains(with_nul));
    CHECK(!t.contains(std::string("a\0", 2)));
    CHECK(t.keys_with_prefix("") == (Words{"a", with_nul, "az", "a\x7f", "a\x80", "\xff"}));
    CHECK(t.keys_with_prefix("a") == (Words{"a", with_nul, "az", "a\x7f", "a\x80"}));
    CHECK_EQ(t.count_prefix("\xff"), std::size_t(1));
}

TEST(clear_leaves_a_usable_empty_trie) {
    ByteTrie t;
    for (const char* w : {"", "one", "only", "two"}) t.insert(w);
    t.clear();
    CHECK_EQ(t.size(), std::size_t(0));
    CHECK_EQ(t.node_count(), std::size_t(0));
    CHECK(!t.contains(""));
    CHECK(!t.contains("one"));
    CHECK(t.keys_with_prefix("").empty());
    CHECK(t.insert("on"));
    CHECK(t.insert("two"));
    CHECK_EQ(t.count_prefix("o"), std::size_t(1));
    CHECK_EQ(t.node_count(), std::size_t(5));
    t.clear();
    t.clear();
    CHECK_EQ(t.count_prefix(""), std::size_t(0));
}

TEST(erasing_first_middle_and_last_branch) {
    ByteTrie t;
    for (const char* w : {"ka", "kb", "kc", "kd", "ke"}) t.insert(w);
    CHECK(t.erase("kc"));
    CHECK(t.keys_with_prefix("k") == (Words{"ka", "kb", "kd", "ke"}));
    CHECK(t.erase("ka"));
    CHECK(t.keys_with_prefix("k") == (Words{"kb", "kd", "ke"}));
    CHECK(t.erase("ke"));
    CHECK(t.keys_with_prefix("k") == (Words{"kb", "kd"}));
    CHECK_EQ(t.node_count(), std::size_t(3));
    CHECK_EQ(t.count_prefix("k"), std::size_t(2));
}

TEST(node_count_follows_shared_paths) {
    ByteTrie t;
    t.insert("abcdef");
    t.insert("abcxyz");
    CHECK_EQ(t.node_count(), std::size_t(9));
    CHECK(t.erase("abcdef"));
    CHECK_EQ(t.node_count(), std::size_t(6));
    CHECK_EQ(t.count_prefix("abc"), std::size_t(1));
    CHECK(!t.erase("abcdef"));
    CHECK(t.erase("abcxyz"));
    CHECK_EQ(t.node_count(), std::size_t(0));
}

static std::size_t nodes_needed(const std::set<std::string>& keys) {
    std::set<std::string> stems;
    for (const std::string& k : keys)
        for (std::size_t n = 1; n <= k.size(); ++n) stems.insert(k.substr(0, n));
    return stems.size();
}

TEST(random_edits_agree_with_a_sorted_set) {
    const char letters[] = {'a', 'b', '\0', '\xc3', '\x80'};
    std::mt19937 gen(2024);
    ByteTrie t;
    std::set<std::string> model;
    auto word = [&] {
        std::string w;
        for (unsigned n = gen() % 5; n > 0; --n) w += letters[gen() % 5];
        return w;
    };
    for (int step = 0; step < 3000; ++step) {
        std::string w = word();
        unsigned op = gen() % 16;
        if (op < 7) {
            CHECK_EQ(t.insert(w), model.insert(w).second);
        } else if (op < 14) {
            CHECK_EQ(t.erase(w), model.erase(w) == 1);
        } else if (step % 40 == 0) {
            t.clear();
            model.clear();
        }
        CHECK_EQ(t.contains(w), model.count(w) == 1);
        std::string p = word();
        Words want;
        for (const std::string& k : model)
            if (k.compare(0, p.size(), p) == 0) want.push_back(k);
        CHECK_EQ(t.count_prefix(p), want.size());
        CHECK_EQ(t.size(), model.size());
        if (step % 4 == 0) {
            CHECK(t.keys_with_prefix(p) == want);
            CHECK_EQ(t.node_count(), nodes_needed(model));
        }
    }
}

TEST_MAIN
