#include <string>
#include <vector>

#include "mini_test.hpp"
#include "words.hpp"

using Strings = std::vector<std::string>;
static std::string word(int i) { return "a-word-long-enough-to-need-the-heap-" + std::to_string(i); }
static Strings all(const Words& w) { return Strings(w.begin(), w.end()); }

TEST(split_and_join) {
    Words w = split_words("  alpha beta  gamma delta epsilon ");
    CHECK_EQ(w.size(), std::size_t(5));
    CHECK(join_words(w) == "alpha beta gamma delta epsilon");
}

TEST(copy_is_independent) {
    Words a;
    for (int i = 0; i < 5; ++i) a.push_back(word(i));
    Words b = a;
    b[0] = "changed";
    CHECK(a[0] == word(0));
    Words small;
    small.push_back(word(9));
    b = small;
    CHECK(all(b) == Strings{word(9)});
}

TEST(erase_and_move_small) {
    Words a = split_words("x y");
    Words b = std::move(a);
    CHECK(join_words(b) == "x y");
    Words c = split_words("p q r s");
    CHECK(*c.erase(c.begin() + 1) == "r");
    CHECK(join_words(c) == "p r s");
}

TEST(push_own_element_when_full) {
    Words w;
    for (int i = 0; i < 4; ++i) w.push_back(word(i));
    w.push_back(w[1]);
    CHECK(all(w) == (Strings{word(0), word(1), word(2), word(3), word(1)}));
}

TEST(insert_when_full) {
    Words w;
    for (int i = 0; i < 4; ++i) w.push_back(word(i));
    CHECK(*w.insert(w.begin() + 1, word(7)) == word(7));
    CHECK(all(w) == (Strings{word(0), word(7), word(1), word(2), word(3)}));
}

TEST(replace_long_list_with_another) {
    Words a, b;
    for (int i = 0; i < 6; ++i) a.push_back(word(i));
    for (int i = 0; i < 9; ++i) b.push_back(word(i + 10));
    a = std::move(b);
    CHECK_EQ(a.size(), std::size_t(9));
    CHECK(a[8] == word(18));
}

TEST_MAIN

