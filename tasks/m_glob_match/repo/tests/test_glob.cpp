#include "glob.hpp"
#include "mini_test.hpp"

TEST(literals_and_question_marks) {
    CHECK(glob_match("abc", "abc"));
    CHECK(!glob_match("abc", "abd"));
    CHECK(glob_match("a?c", "axc"));
    CHECK(!glob_match("a?c", "ac"));
    CHECK(glob_match("", ""));
}

TEST(stars_backtrack) {
    CHECK(glob_match("a*b*c", "aXbYbZc"));
    CHECK(glob_match("*.txt", "notes.final.txt"));
    CHECK(!glob_match("*.txt", "notes.txt.bak"));
    CHECK(glob_match("a**", "a"));
    CHECK(glob_match("*", ""));
}

TEST(classes_and_ranges) {
    CHECK(glob_match("file[0-9].log", "file7.log"));
    CHECK(!glob_match("file[0-9].log", "fileA.log"));
    CHECK(glob_match("[abc][abc]", "ca"));
    CHECK(!glob_match("[z-a]", "m"));
}

TEST(negated_class) {
    CHECK(glob_match("[!0-9]x", "ax"));
    CHECK(!glob_match("[!0-9]x", "5x"));
}

TEST(close_bracket_as_first_member) {
    CHECK(glob_match("[]a]", "]"));
    CHECK(glob_match("[]a]", "a"));
    CHECK(glob_match("[!]]", "x"));
    CHECK(!glob_match("[!]]", "]"));
}

TEST(dash_at_the_edges_of_a_class) {
    CHECK(glob_match("[a-]", "-"));
    CHECK(glob_match("[-a]", "-"));
    CHECK(glob_match("x[a-]y", "xay"));
}

TEST(escapes_and_unclosed_brackets) {
    CHECK(glob_match("\\*", "*"));
    CHECK(!glob_match("\\*", "a"));
    CHECK(glob_match("[ab", "[ab"));
    CHECK(glob_match("a\\", "a\\"));
}

TEST_MAIN

