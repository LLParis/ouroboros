#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "tally/algo.hpp"
#include "tally/bag.hpp"

using Words = std::vector<std::string>;

TEST(count_ints_by_key) {
    const std::vector<int> values{3, 1, 3, 3, 2};
    const auto counts = tally::count_by_key(values);
    CHECK_EQ(counts.size(), std::size_t(3));
    CHECK_EQ(counts.at(3), std::size_t(3));
    CHECK_EQ(counts.at(1), std::size_t(1));
}

TEST(group_words_by_key) {
    const Words words{"pear", "fig", "pear", "kiwi"};
    const auto groups = tally::group_by_key(words);
    CHECK_EQ(groups.size(), std::size_t(3));
    CHECK(groups.at("pear") == (Words{"pear", "pear"}));
    CHECK(groups.at("fig") == Words{"fig"});
}

TEST(distinct_ints) {
    const std::vector<int> values{5, -1, 5, 0, -1};
    CHECK(tally::distinct_keys(values) == (std::vector<int>{-1, 0, 5}));
}

TEST(bag_adds_and_counts) {
    tally::Bag<std::string> bag;
    CHECK(bag.add("ant"));
    CHECK(bag.add("bee"));
    CHECK(bag.add("ant"));
    CHECK_EQ(bag.size(), std::size_t(3));
    CHECK_EQ(bag.count("ant"), std::size_t(2));
    CHECK_EQ(bag.count("cat"), std::size_t(0));
}

TEST(bag_keeps_its_limit) {
    tally::Bag<int> bag(2);
    CHECK(bag.add(1));
    CHECK(bag.add(2));
    CHECK(!bag.add(3));
    CHECK_EQ(bag.size(), std::size_t(2));
    CHECK_EQ(bag.limit(), std::size_t(2));
}

TEST(bag_values_in_order) {
    tally::Bag<int> bag;
    for (const int v : {4, 2, 9, 2}) bag.add(v);
    CHECK(bag.values() == (std::vector<int>{4, 2, 9, 2}));
}

TEST(bag_distinct_keys_fold_case) {
    tally::Bag<std::string> bag;
    for (const char* word : {"Owl", "owl", "emu", "OWL"}) bag.add(word);
    CHECK(bag.distinct() == (Words{"emu", "owl"}));
}

TEST(bag_most_common) {
    tally::Bag<int> bag;
    for (const int v : {7, 3, 7, 1, 7, 3}) bag.add(v);
    CHECK_EQ(bag.most_common(), 7);
}

TEST(bag_distinct_with_an_alias) {
    tally::Bag<std::string> bag;
    bag.alias("colour", "color");
    for (const char* word : {"color", "Colour", "hue"}) bag.add(word);
    CHECK(bag.distinct() == (Words{"color", "hue"}));
}

TEST_MAIN
