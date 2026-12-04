#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <list>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "show.hpp"
#include "table.hpp"
#include "report.hpp"
#include "inventory.hpp"
#include "mini_test.hpp"

using show::to_text;

std::string builtin_only_line();
std::string other_unit_line();

// An application type in the global namespace.
struct Tag {
    int id;
};
void append(std::string& out, const Tag& tag) {
    out += '#';
    show::append(out, tag.id);
}

namespace client {
struct Color {
    int r, g, b;
};
void append(std::string& out, const Color& color) {
    out += "rgb" + show::to_text(std::vector<int>{color.r, color.g, color.b});
}
}  // namespace client

TEST(string_literals_and_pointers_are_text) {
    CHECK(to_text("abc") == "abc");
    const char* pointer = "pointed";
    CHECK(to_text(pointer) == "pointed");
    const char* nothing = nullptr;
    CHECK(to_text(nothing) == "(null)");
    char buffer[] = "array";
    CHECK(to_text(buffer) == "array");
    CHECK(to_text(std::vector<const char*>{"a", "b"}) == "[\"a\", \"b\"]");
    CHECK(to_text(std::pair<const char*, int>("k", 1)) == "(\"k\", 1)");
    CHECK(to_text(std::vector<const char*>{"a", nullptr}) == "[\"a\", (null)]");
    CHECK(to_text(std::make_pair("lit", "eral")) == "(\"lit\", \"eral\")");
}

TEST(chars_are_characters) {
    CHECK(to_text('x') == "x");
    CHECK(to_text(std::vector<char>{'a', 'b'}) == "['a', 'b']");
    CHECK(to_text(std::pair<char, bool>('q', true)) == "('q', true)");
    CHECK(to_text(std::optional<char>('z')) == "'z'");
    CHECK(to_text(std::vector<std::vector<char>>{{'a'}, {}}) == "[['a'], []]");
}

TEST(every_integer_type_is_a_number) {
    CHECK(to_text(5L) == "5");
    CHECK(to_text(5U) == "5");
    CHECK(to_text(std::size_t(77)) == "77");
    CHECK(to_text(static_cast<short>(-3)) == "-3");
    CHECK(to_text(static_cast<signed char>(65)) == "65");
    CHECK(to_text(static_cast<unsigned char>(66)) == "66");
    CHECK(to_text(std::uint8_t(200)) == "200");
    CHECK(to_text(std::numeric_limits<long long>::min()) == "-9223372036854775808");
    CHECK(to_text(std::numeric_limits<unsigned long long>::max()) == "18446744073709551615");
    CHECK(to_text(std::vector<std::size_t>{1, 2}) == "[1, 2]");
    CHECK(to_text(std::vector<int>{1, 2}.size()) == "2");
}

TEST(reals_use_the_short_form) {
    CHECK(to_text(0.5f) == "0.5");
    CHECK(to_text(1.0 / 3.0) == "0.333333");
    CHECK(to_text(100.0) == "100");
    CHECK(to_text(-1.5e-7) == "-1.5e-07");
    CHECK(to_text(std::vector<float>{1.5f, 2.0f}) == "[1.5, 2]");
}

TEST(containers_nest_in_any_combination) {
    CHECK(to_text(std::vector<std::pair<int, int>>{{1, 2}, {3, 4}}) == "[(1, 2), (3, 4)]");
    CHECK(to_text(std::vector<std::optional<int>>{std::nullopt, 3}) == "[none, 3]");
    CHECK(to_text(std::optional<std::pair<std::string, int>>({"a", 1})) == "(\"a\", 1)");
    CHECK(to_text(std::pair<std::optional<int>, std::vector<std::string>>(std::nullopt, {"x"})) ==
          "(none, [\"x\"])");
    CHECK(to_text(std::vector<std::vector<std::pair<char, bool>>>{{{'a', true}}, {}}) == "[[('a', true)], []]");
    CHECK(to_text(std::pair<std::pair<int, int>, std::optional<std::vector<int>>>({1, 2}, std::vector<int>{3})) ==
          "((1, 2), [3])");
    CHECK(to_text(std::optional<std::optional<std::vector<std::pair<int, std::string>>>>(
              std::vector<std::pair<int, std::string>>{{1, "one"}})) == "[(1, \"one\")]");
}

TEST(optional_holds_the_element_form) {
    CHECK(to_text(std::optional<std::string>("x")) == "\"x\"");
    CHECK(to_text(std::optional<std::string>()) == "none");
    CHECK(to_text(std::optional<const char*>("c")) == "\"c\"");
    CHECK(to_text(std::optional<std::optional<std::string>>(std::optional<std::string>("deep"))) == "\"deep\"");
    CHECK(to_text(std::vector<std::optional<std::string>>{std::string("a"), std::nullopt}) == "[\"a\", none]");
    CHECK(to_text(std::optional<bool>(false)) == "false");
}

TEST(join_takes_any_range) {
    CHECK(show::join(std::set<int>{3, 1, 2}, " < ") == "1 < 2 < 3");
    const int numbers[] = {4, 5, 6};
    CHECK(show::join(numbers, "") == "456");
    CHECK(show::join(std::list<std::string>{"x", "y"}, "/") == "x/y");
    CHECK(show::join(std::initializer_list<double>{0.5, 1.5}, " ") == "0.5 1.5");
    CHECK(show::join(std::set<std::string>{}, ",") == "");
}

TEST(join_uses_the_outside_form) {
    CHECK(show::join(std::vector<std::string>{"a b", "c"}, ", ") == "a b, c");
    CHECK(show::join(std::vector<char>{'h', 'i'}, "") == "hi");
    CHECK(show::join(std::vector<const char*>{"p", "q"}, "+") == "p+q");
    CHECK(show::join(std::vector<std::vector<std::string>>{{"a"}, {"b", "c"}}, ";") == "[\"a\"];[\"b\", \"c\"]");
    CHECK(show::join(std::vector<shop::Money>{{100}, {250}}, " + ") == "$1.00 + $2.50");
}

TEST(application_types_take_part_everywhere) {
    CHECK(to_text(Tag{7}) == "#7");
    CHECK(to_text(std::vector<Tag>{{1}, {2}}) == "[#1, #2]");
    CHECK(to_text(std::optional<Tag>(Tag{3})) == "#3");
    CHECK(to_text(client::Color{1, 2, 3}) == "rgb[1, 2, 3]");
    CHECK(to_text(std::pair<client::Color, Tag>({0, 0, 9}, {4})) == "(rgb[0, 0, 9], #4)");
    CHECK(to_text(std::vector<std::optional<std::pair<Tag, client::Color>>>{std::nullopt}) == "[none]");
    CHECK(show::join(std::vector<Tag>{{5}, {6}}, "") == "#5#6");
    CHECK(to_text(std::optional<shop::Item>(shop::Item{"pin", 2, {10}})) == "pin x2 @ $0.10");
}

TEST(table_cells_of_many_types) {
    show::Table table({"what", "c", "n", "ok"});
    table.add_row("literal", 'x', 5L, true);
    table.add_row(std::string("s"), 'y', std::size_t(12345), false);
    table.add_row(Tag{1}, 'z', 0.5, std::optional<int>());
    CHECK(table.render() ==
          "what    | c | n     | ok\n"
          "literal | x | 5     | true\n"
          "s       | y | 12345 | false\n"
          "#1      | z | 0.5   | none\n");
}

TEST(other_units_agree) {
    CHECK(builtin_only_line() == "lit 7 9 true 0.25");
    CHECK(other_unit_line() == "[(\"new\", 2.1), (\"old\", none)] 1.0<1.5");
}

TEST(reports) {
    CHECK(shop::summary({}) == "0 kinds, 0 pieces, worth $0.00, mean price 0, first (\"\", 0), largest stock none");
    CHECK(shop::stock_table({}) == "item | qty | price | in stock\n");
    const std::vector<shop::Item> items = {{"washer", 3, {1}}, {"nut", 40, {7}}, {"gear", 1, {1999}}};
    CHECK(shop::summary(items) ==
          "3 kinds, 44 pieces, worth $22.82, mean price 6.69, first (\"washer\", 3), largest stock 40");
    CHECK(shop::stock_table(items) ==
          "item   | qty | price  | in stock\n"
          "washer | 3   | $0.01  | true\n"
          "nut    | 40  | $0.07  | true\n"
          "gear   | 1   | $19.99 | true\n");
}

TEST_MAIN
