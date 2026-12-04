#include <cstdint>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "ser/serialize.hpp"
#include "shop.hpp"

TEST(scalars) {
    CHECK(ser::to_text(true) == "true");
    CHECK(ser::to_text(false) == "false");
    CHECK(ser::to_text(42) == "42");
    CHECK(ser::to_text(std::int64_t(-9000000000)) == "-9000000000");
    CHECK(ser::to_text(1.5) == "1.5");
    CHECK(ser::to_text(0.1) == "0.1");
    CHECK(ser::to_text(2.0f) == "2");
}

TEST(chars_are_strings) {
    CHECK(ser::to_text('x') == "\"x\"");
    CHECK(ser::to_text(std::vector<char>{'o', 'k'}) == "[\"o\",\"k\"]");
}

TEST(strings_are_quoted) {
    CHECK(ser::to_text(std::string("plain")) == "\"plain\"");
    CHECK(ser::to_text(std::string("say \"hi\"")) == "\"say \\\"hi\\\"\"");
    CHECK(ser::to_text(std::string_view("a\\b")) == "\"a\\\\b\"");
    CHECK(ser::to_text(std::string("two\nlines")) == "\"two\\nlines\"");
}

TEST(sequences) {
    CHECK(ser::to_text(std::vector<int>{1, 2, 3}) == "[1,2,3]");
    CHECK(ser::to_text(std::vector<int>{}) == "[]");
    CHECK(ser::to_text(std::list<std::string>{"a", "b"}) == "[\"a\",\"b\"]");
    CHECK(ser::to_text(std::set<int>{3, 1, 2}) == "[1,2,3]");
    CHECK(ser::to_text(std::vector<std::vector<int>>{{1}, {}, {2, 3}}) == "[[1],[],[2,3]]");
}

TEST(maps) {
    const std::map<std::string, int> plain{{"b", 2}, {"a", 1}};
    CHECK(ser::to_text(plain) == "{\"a\":1,\"b\":2}");
    const std::map<std::string, std::vector<int>> lists{{"xs", {1, 2}}, {"none", {}}};
    CHECK(ser::to_text(lists) == "{\"none\":[],\"xs\":[1,2]}");
    CHECK(ser::to_text(std::map<std::string, int>{}) == "{}");
}

TEST(optionals) {
    CHECK(ser::to_text(std::optional<int>()) == "null");
    CHECK(ser::to_text(std::optional<int>(7)) == "7");
    const std::vector<std::optional<int>> holes{1, std::nullopt, 3};
    CHECK(ser::to_text(holes) == "[1,null,3]");
}

TEST(pairs_and_tuples) {
    CHECK(ser::to_text(std::pair<int, std::string>(1, "a")) == "[1,\"a\"]");
    CHECK(ser::to_text(std::tuple<bool, double, std::string>(true, 0.5, "z")) ==
          "[true,0.5,\"z\"]");
}

TEST(described_point) { CHECK(ser::to_text(shop::Point{3, -4}) == "{\"x\":3,\"y\":-4}"); }

TEST(order_receipt) {
    shop::Order order;
    order.id = 17;
    order.items = {{"pen", 2, 1.25}, {"ink", 1, 4.5}};
    order.tags = {{"gift", 1}};
    order.drop = {5, 6};
    CHECK(shop::receipt(order) ==
          "{\"id\":17,\"items\":[{\"name\":\"pen\",\"count\":2,\"price\":1.25},"
          "{\"name\":\"ink\",\"count\":1,\"price\":4.5}],\"note\":null,"
          "\"tags\":{\"gift\":1},\"drop\":{\"x\":5,\"y\":6}}");
    order.note = "leave at door";
    CHECK(ser::to_text(order).find("\"note\":\"leave at door\"") != std::string::npos);
}

TEST_MAIN
