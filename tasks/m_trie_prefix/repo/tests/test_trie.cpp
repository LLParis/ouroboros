#include <string>
#include <vector>

#include "byte_trie.hpp"
#include "mini_test.hpp"

using Words = std::vector<std::string>;

TEST(stores_and_finds_keys) {
    ByteTrie t;
    CHECK(t.insert("tea"));
    CHECK(t.insert("ten"));
    CHECK(t.insert("to"));
    CHECK(t.contains("tea"));
    CHECK(t.contains("to"));
    CHECK(!t.contains("te"));
    CHECK(!t.contains("teas"));
    CHECK_EQ(t.size(), std::size_t(3));
    CHECK_EQ(t.node_count(), std::size_t(5));
}

TEST(counts_keys_under_a_prefix) {
    ByteTrie t;
    for (const char* w : {"car", "cart", "carbon", "dog"}) t.insert(w);
    CHECK_EQ(t.count_prefix("car"), std::size_t(3));
    CHECK_EQ(t.count_prefix("ca"), std::size_t(3));
    CHECK_EQ(t.count_prefix("cart"), std::size_t(1));
    CHECK_EQ(t.count_prefix("d"), std::size_t(1));
    CHECK_EQ(t.count_prefix(""), std::size_t(4));
    CHECK_EQ(t.count_prefix("carts"), std::size_t(0));
    CHECK_EQ(t.count_prefix("x"), std::size_t(0));
}

TEST(erasing_a_longer_key_keeps_the_shorter_one) {
    ByteTrie t;
    t.insert("car");
    t.insert("cart");
    CHECK(t.erase("cart"));
    CHECK(t.contains("car"));
    CHECK(!t.contains("cart"));
    CHECK_EQ(t.count_prefix("car"), std::size_t(1));
    CHECK_EQ(t.node_count(), std::size_t(3));
}

TEST(erasing_a_missing_key_changes_nothing) {
    ByteTrie t;
    t.insert("cart");
    CHECK(!t.erase("dog"));
    CHECK(!t.erase("carts"));
    CHECK_EQ(t.size(), std::size_t(1));
    CHECK_EQ(t.count_prefix("car"), std::size_t(1));
}

TEST(lists_keys_in_order) {
    ByteTrie t;
    for (const char* w : {"b", "ab", "a", "abc", "aa"}) t.insert(w);
    CHECK(t.keys_with_prefix("a") == (Words{"a", "aa", "ab", "abc"}));
    CHECK(t.keys_with_prefix("") == (Words{"a", "aa", "ab", "abc", "b"}));
    CHECK(t.keys_with_prefix("zz").empty());
}

TEST(erasing_one_branch_keeps_its_neighbours) {
    ByteTrie t;
    for (const char* w : {"apple", "apply", "apt"}) t.insert(w);
    CHECK(t.erase("apply"));
    CHECK(t.contains("apple"));
    CHECK(t.contains("apt"));
    CHECK_EQ(t.count_prefix("ap"), std::size_t(2));
    CHECK_EQ(t.node_count(), std::size_t(6));
}

TEST(erasing_every_key_empties_the_trie) {
    ByteTrie t;
    for (const char* w : {"ox", "oy", "oz", "owl"}) t.insert(w);
    CHECK(t.erase("oy"));
    CHECK(t.erase("ox"));
    CHECK(t.erase("owl"));
    CHECK(t.erase("oz"));
    CHECK_EQ(t.size(), std::size_t(0));
    CHECK_EQ(t.node_count(), std::size_t(0));
}

TEST_MAIN

