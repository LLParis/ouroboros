#include "tally/algo.hpp"

#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "tally/bag.hpp"
#include "units.hpp"

using Words = std::vector<std::string>;
using units::Tag;
using Tags = std::vector<Tag>;

TEST(word_counts_fold_case) {
    const Words words{"Apple", "apple", "APPLE", "pear"};
    const auto counts = tally::count_by_key(words);
    CHECK_EQ(counts.size(), std::size_t(2));
    CHECK_EQ(counts.at("apple"), std::size_t(3));
    CHECK_EQ(counts.at("pear"), std::size_t(1));
}

TEST(word_groups_fold_case_and_keep_values) {
    const Words words{"B", "a", "b", "A", "c"};
    const auto groups = tally::group_by_key(words);
    CHECK_EQ(groups.size(), std::size_t(3));
    CHECK(groups.at("b") == (Words{"B", "b"}));
    CHECK(groups.at("a") == (Words{"a", "A"}));
}

TEST(distinct_words_fold_case) {
    const Words words{"Yak", "x", "X", "yak", "Zebu"};
    CHECK(tally::distinct_keys(words) == (Words{"x", "yak", "zebu"}));
}

TEST(client_type_counts_by_its_own_key) {
    const Tags tags{{"red"}, {" RED "}, {"blue"}, {"Red"}};
    const auto counts = tally::count_by_key(tags);
    CHECK_EQ(counts.size(), std::size_t(2));
    CHECK_EQ(counts.at(Tag{"RED"}), std::size_t(3));
    CHECK_EQ(counts.at(Tag{"BLUE"}), std::size_t(1));
}

TEST(client_type_distinct_keys) {
    const Tags tags{{"b"}, {" a"}, {"B "}, {"A"}};
    CHECK(tally::distinct_keys(tags) == (Tags{{"A"}, {"B"}}));
}

TEST(client_type_groups_keep_values) {
    const Tags tags{{"x "}, {"y"}, {"X"}};
    const auto groups = tally::group_by_key(tags);
    CHECK_EQ(groups.size(), std::size_t(2));
    CHECK(groups.at(Tag{"X"}) == (Tags{{"x "}, {"X"}}));
}

TEST(bag_count_applies_aliases) {
    tally::Bag<std::string> bag;
    bag.alias("colour", "color");
    for (const char* word : {"color", "COLOUR", "colour", "hue"}) bag.add(word);
    CHECK_EQ(bag.count("color"), std::size_t(3));
    CHECK_EQ(bag.count("Colour"), std::size_t(3));
    CHECK_EQ(bag.count("hue"), std::size_t(1));
}

TEST(bag_most_common_applies_aliases) {
    tally::Bag<std::string> bag;
    bag.alias("grey", "gray");
    for (const char* word : {"gray", "Grey", "grey", "blue", "blue"}) bag.add(word);
    CHECK(bag.most_common() == "gray");
    bag.alias("blue", "navy");
    bag.add("navy");
    bag.add("navy");
    CHECK(bag.most_common() == "navy");
}

TEST(bag_ties_go_to_the_smallest_key) {
    tally::Bag<int> bag;
    for (const int v : {9, 4, 9, 4, 6}) bag.add(v);
    CHECK_EQ(bag.most_common(), 4);
    tally::Bag<std::string> words;
    for (const char* word : {"mole", "Cat", "mole", "cat", "Ant"}) words.add(word);
    CHECK(words.most_common() == "cat");
}

TEST(an_empty_bag_has_no_most_common) {
    tally::Bag<int> bag;
    bool threw = false;
    try {
        bag.most_common();
    } catch (const std::logic_error&) {
        threw = true;
    }
    CHECK(threw);
    tally::Bag<int> none(0);
    CHECK(!none.add(1));
    CHECK_EQ(none.size(), std::size_t(0));
}

TEST(a_later_alias_replaces_and_aliases_do_not_chain) {
    tally::Bag<int> bag;
    bag.alias(1, 2);
    bag.alias(2, 3);
    for (const int v : {1, 2, 3}) bag.add(v);
    CHECK_EQ(bag.count(1), std::size_t(1));
    CHECK_EQ(bag.count(3), std::size_t(2));
    bag.alias(1, 3);
    CHECK_EQ(bag.count(3), std::size_t(3));
    CHECK(bag.distinct() == std::vector<int>{3});
}

TEST(bag_of_a_client_type) {
    tally::Bag<Tag> bag;
    bag.alias(Tag{"CRIMSON"}, Tag{"RED"});
    for (const char* text : {"red", " crimson", "Blue", "RED "}) bag.add(Tag{text});
    CHECK_EQ(bag.count(Tag{"  red"}), std::size_t(3));
    CHECK(bag.most_common() == Tag{"RED"});
    CHECK(bag.distinct() == (Tags{{"BLUE"}, {"RED"}}));
}

TEST(bag_values_keep_the_original_text) {
    tally::Bag<std::string> bag(3);
    for (const char* word : {"One", "two", "THREE", "four"}) bag.add(word);
    CHECK(bag.values() == (Words{"One", "two", "THREE"}));
    CHECK_EQ(bag.count("one"), std::size_t(1));
    CHECK_EQ(bag.count("four"), std::size_t(0));
}

TEST(algorithms_and_bags_agree_without_aliases) {
    const Words words{"Fox", "dog", "FOX", "Dog", "fox", "eel"};
    tally::Bag<std::string> bag;
    for (const std::string& word : words) bag.add(word);
    const auto counts = tally::count_by_key(words);
    CHECK_EQ(counts.at("fox"), bag.count("fOx"));
    CHECK(tally::distinct_keys(words) == bag.distinct());
    CHECK(bag.most_common() == "fox");
}

TEST_MAIN
