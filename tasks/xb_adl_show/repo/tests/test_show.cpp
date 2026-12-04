#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "show.hpp"
#include "inventory.hpp"
#include "table.hpp"
#include "report.hpp"

using show::to_text;

TEST(numbers) {
    CHECK(to_text(42) == "42");
    CHECK(to_text(-7) == "-7");
    CHECK(to_text(2.5) == "2.5");
    CHECK(to_text(1000000.0) == "1e+06");
}

TEST(bools_and_strings) {
    CHECK(to_text(true) == "true");
    CHECK(to_text(false) == "false");
    CHECK(to_text(std::string("plain text")) == "plain text");
    CHECK(to_text(std::string()) == "");
}

TEST(vectors) {
    CHECK(to_text(std::vector<int>{3, 1, 2}) == "[3, 1, 2]");
    CHECK(to_text(std::vector<int>{}) == "[]");
    CHECK(to_text(std::vector<std::string>{"a", "b"}) == "[\"a\", \"b\"]");
    CHECK(to_text(std::vector<bool>{true, false}) == "[true, false]");
}

TEST(vectors_of_vectors) {
    CHECK(to_text(std::vector<std::vector<int>>{{1, 2}, {}, {3}}) == "[[1, 2], [], [3]]");
}

TEST(pairs_and_optionals) {
    CHECK(to_text(std::pair<std::string, int>("nut", 12)) == "(\"nut\", 12)");
    CHECK(to_text(std::pair<int, double>(1, 0.5)) == "(1, 0.5)");
    CHECK(to_text(std::optional<int>(5)) == "5");
    CHECK(to_text(std::optional<int>()) == "none");
    CHECK(to_text(std::pair<std::vector<int>, bool>({1, 2}, true)) == "([1, 2], true)");
}

TEST(application_types) {
    const shop::Item nut{"nut", 12, {5}};
    CHECK(to_text(shop::Money{1250}) == "$12.50");
    CHECK(to_text(shop::Money{-50}) == "-$0.50");
    CHECK(to_text(nut) == "nut x12 @ $0.05");
    CHECK(to_text(std::vector<shop::Item>{nut, {"bolt", 0, {125}}}) == "[nut x12 @ $0.05, bolt x0 @ $1.25]");
}

TEST(join_puts_separators_between) {
    CHECK(show::join(std::vector<int>{1, 2, 3}, "-") == "1-2-3");
    CHECK(show::join(std::vector<std::string>{"a", "b"}, ", ") == "a, b");
    CHECK(show::join(std::vector<int>{}, ", ") == "");
}

TEST(table_of_stock) {
    const std::vector<shop::Item> items = {{"nut", 12, {5}}, {"bolt", 0, {125}}};
    CHECK(shop::stock_table(items) ==
          "item | qty | price | in stock\n"
          "nut  | 12  | $0.05 | true\n"
          "bolt | 0   | $1.25 | false\n");
}

TEST(summary_line) {
    const std::vector<shop::Item> items = {{"nut", 12, {5}}, {"bolt", 0, {125}}};
    CHECK(shop::summary(items) ==
          "2 kinds, 12 pieces, worth $0.60, mean price 0.65, first (\"nut\", 12), largest stock 12");
}

TEST_MAIN
