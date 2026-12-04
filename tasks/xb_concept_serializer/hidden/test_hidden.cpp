#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "ser/serialize.hpp"
#include "shop.hpp"

namespace inv {

struct NoFields {
    int x = 0;
};

class Basket {
public:
    std::string owner;
    std::vector<int> items;
    std::vector<int>::const_iterator begin() const { return items.begin(); }
    std::vector<int>::const_iterator end() const { return items.end(); }
    friend void serialize_fields(ser::FieldWriter& w, const Basket& b) {
        w.field("owner", b.owner);
        w.field("size", static_cast<int>(b.items.size()));
    }
};

struct Label {
    std::string text;
    operator std::string_view() const { return text; }
};
void serialize_fields(ser::FieldWriter& w, const Label& l) { w.field("label", l.text); }

struct Badge {
    char code[6] = "AB";
    unsigned char level = 200;
    signed char delta = -1;
};
void serialize_fields(ser::FieldWriter& w, const Badge& b) {
    w.field("code", b.code);
    w.field("level", b.level);
    w.field("delta", b.delta);
}

struct Nothing {};
void serialize_fields(ser::FieldWriter&, const Nothing&) {}

struct Odd {
    std::string v = "v";
};
void serialize_fields(ser::FieldWriter& w, const Odd& o) {
    w.field("say \"x\"", o.v);
    w.field("tab\there", 1);
}

}  // namespace inv

namespace outer::inner {

struct Deep {
    std::optional<shop::Point> at;
    std::map<int, std::vector<std::optional<char>>> marks;
    std::tuple<> none;
};
void serialize_fields(ser::FieldWriter& w, const Deep& d) {
    w.field("at", d.at);
    w.field("marks", d.marks);
    w.field("none", d.none);
}

}  // namespace outer::inner

struct Globe {
    int r = 1;
};
void serialize_fields(ser::FieldWriter& w, const Globe& g) { w.field("r", g.r); }

TEST(small_integers_are_numbers) {
    CHECK(ser::to_text(std::uint8_t(200)) == "200");
    CHECK(ser::to_text(static_cast<signed char>(-3)) == "-3");
    CHECK(ser::to_text(static_cast<unsigned char>(65)) == "65");
    CHECK(ser::to_text(std::int8_t(5)) == "5");
    CHECK(ser::to_text(short(-7)) == "-7");
    CHECK(ser::to_text(std::numeric_limits<std::uint64_t>::max()) == "18446744073709551615");
    CHECK(ser::to_text(std::vector<std::uint8_t>{1, 255}) == "[1,255]");
}

TEST(chars_inside_other_values) {
    CHECK(ser::to_text(std::optional<char>('q')) == "\"q\"");
    CHECK(ser::to_text(std::vector<std::optional<char>>{'a', std::nullopt}) == "[\"a\",null]");
    CHECK((ser::to_text(std::map<std::string, char>{{"k", 'v'}}) == "{\"k\":\"v\"}"));
    CHECK((ser::to_text(std::pair<char, int>('c', 1)) == "[\"c\",1]"));
    CHECK(ser::to_text('"') == "\"\\\"\"");
}

TEST(string_escapes) {
    CHECK(ser::to_text(std::string("a\tb")) == "\"a\\tb\"");
    CHECK(ser::to_text(std::string("\r")) == "\"\\r\"");
    CHECK(ser::to_text(std::string("\x01")) == "\"\\u0001\"");
    CHECK(ser::to_text(std::string("x\x1f")) == "\"x\\u001f\"");
    CHECK(ser::to_text(std::string("a\0b", 3)) == "\"a\\u0000b\"");
    CHECK(ser::to_text(std::string("caf\xc3\xa9")) == "\"caf\xc3\xa9\"");
    CHECK(ser::to_text(std::string("\x7f")) == "\"\x7f\"");
}

TEST(floating_point_text) {
    CHECK(ser::to_text(0.1 + 0.2) == "0.30000000000000004");
    CHECK(ser::to_text(1e300) == "1e+300");
    CHECK(ser::to_text(-2.0) == "-2");
    CHECK(ser::to_text(std::numeric_limits<double>::quiet_NaN()) == "null");
    CHECK(ser::to_text(std::numeric_limits<double>::infinity()) == "null");
    CHECK(ser::to_text(-std::numeric_limits<float>::infinity()) == "null");
    CHECK(ser::to_text(std::vector<double>{std::nan(""), 1.0}) == "[null,1]");
}

TEST(map_keys_are_strings) {
    CHECK((ser::to_text(std::map<int, std::string>{{2, "b"}, {1, "a"}}) ==
           "{\"1\":\"a\",\"2\":\"b\"}"));
    CHECK((ser::to_text(std::map<bool, int>{{true, 1}, {false, 0}}) == "{\"false\":0,\"true\":1}"));
    CHECK((ser::to_text(std::map<char, int>{{'a', 1}}) == "{\"a\":1}"));
    CHECK((ser::to_text(std::map<std::pair<int, int>, int>{{{1, 2}, 3}}) == "{\"[1,2]\":3}"));
    CHECK((ser::to_text(std::map<std::string, int>{{"a\"b", 1}}) == "{\"a\\\"b\":1}"));
    CHECK((ser::to_text(std::map<double, int>{{0.5, 1}}) == "{\"0.5\":1}"));
    CHECK((ser::to_text(std::unordered_map<std::string, std::vector<int>>{{"k", {1}}}) ==
           "{\"k\":[1]}"));
    CHECK((ser::to_text(std::multimap<int, int>{{1, 2}, {1, 3}}) == "{\"1\":2,\"1\":3}"));
}

TEST(described_types_win) {
    const inv::Basket basket{"ann", {4, 5}};
    CHECK(ser::to_text(basket) == "{\"owner\":\"ann\",\"size\":2}");
    CHECK(ser::to_text(std::vector<inv::Basket>{basket}) == "[{\"owner\":\"ann\",\"size\":2}]");
    CHECK(ser::to_text(inv::Label{"hi"}) == "{\"label\":\"hi\"}");
    CHECK(ser::to_text(Globe{}) == "{\"r\":1}");
}

TEST(std_array_is_a_sequence) {
    CHECK((ser::to_text(std::array<int, 3>{1, 2, 3}) == "[1,2,3]"));
    CHECK((ser::to_text(std::array<std::optional<int>, 2>{std::nullopt, 4}) == "[null,4]"));
    CHECK((ser::to_text(std::array<int, 0>{}) == "[]"));
    CHECK((ser::to_text(std::array<char, 2>{'h', 'i'}) == "[\"h\",\"i\"]"));
}

TEST(c_arrays) {
    const int numbers[3] = {1, 2, 3};
    CHECK(ser::to_text(numbers) == "[1,2,3]");
    const shop::Point points[2] = {{1, 2}, {3, 4}};
    CHECK(ser::to_text(points) == "[{\"x\":1,\"y\":2},{\"x\":3,\"y\":4}]");
    const std::string words[2] = {"a", "b"};
    CHECK(ser::to_text(words) == "[\"a\",\"b\"]");
}

TEST(nesting_in_any_order) {
    CHECK(ser::to_text(std::optional<std::vector<int>>(std::vector<int>{1, 2})) == "[1,2]");
    const std::vector<std::map<std::string, std::optional<int>>> maps{
        {{"a", 1}, {"b", std::nullopt}}, {}};
    CHECK(ser::to_text(maps) == "[{\"a\":1,\"b\":null},{}]");
    CHECK((ser::to_text(std::pair<int, shop::Point>(1, {2, 3})) == "[1,{\"x\":2,\"y\":3}]"));
    CHECK(ser::to_text(std::optional<shop::Point>(shop::Point{0, 0})) == "{\"x\":0,\"y\":0}");
    CHECK((ser::to_text(std::map<std::string, shop::Point>{{"p", {1, 1}}}) ==
           "{\"p\":{\"x\":1,\"y\":1}}"));
    const std::tuple<std::optional<std::pair<int, std::string>>, std::vector<std::tuple<>>> mixed{
        std::pair<int, std::string>(1, "z"), {std::tuple<>{}}};
    CHECK(ser::to_text(mixed) == "[[1,\"z\"],[[]]]");
    const std::deque<std::list<std::optional<std::string>>> lists{{"x", std::nullopt}};
    CHECK(ser::to_text(lists) == "[[\"x\",null]]");
}

TEST(described_inside_described) {
    outer::inner::Deep deep;
    deep.at = shop::Point{1, 2};
    deep.marks[3] = {'a', std::nullopt};
    CHECK(ser::to_text(deep) == "{\"at\":{\"x\":1,\"y\":2},\"marks\":{\"3\":[\"a\",null]},\"none\":[]}");
    CHECK(ser::to_text(outer::inner::Deep{}) == "{\"at\":null,\"marks\":{},\"none\":[]}");
    CHECK((ser::to_text(std::map<int, std::optional<inv::Basket>>{{1, std::nullopt}}) ==
           "{\"1\":null}"));
}

TEST(serializable_says_what_is_accepted) {
    CHECK(ser::serializable<int>);
    CHECK(ser::serializable<std::string>);
    CHECK(ser::serializable<shop::Order>);
    CHECK(ser::serializable<std::vector<std::vector<shop::Point>>>);
    CHECK((ser::serializable<std::map<int, std::optional<inv::Basket>>>));
    CHECK(!ser::serializable<inv::NoFields>);
    CHECK(!ser::serializable<std::vector<inv::NoFields>>);
    CHECK(!ser::serializable<std::optional<inv::NoFields>>);
    CHECK((!ser::serializable<std::map<std::string, inv::NoFields>>));
    CHECK((!ser::serializable<std::map<inv::NoFields, int>>));
    CHECK((!ser::serializable<std::pair<int, inv::NoFields>>));
    CHECK(!ser::serializable<std::vector<std::optional<inv::NoFields>>>);
    CHECK(!ser::serializable<int*>);
}

TEST(other_standard_ranges) {
    CHECK(ser::to_text(std::vector<bool>{true, false}) == "[true,false]");
    CHECK(ser::to_text(std::set<std::string>{"b", "a"}) == "[\"a\",\"b\"]");
    CHECK(ser::to_text(std::vector<std::string_view>{"s"}) == "[\"s\"]");
    const int raw[2] = {7, 8};
    CHECK(ser::to_text(std::span<const int>(raw)) == "[7,8]");
}

TEST(empty_and_odd_members) {
    CHECK(ser::to_text(inv::Nothing{}) == "{}");
    CHECK(ser::to_text(inv::Odd{}) == "{\"say \\\"x\\\"\":\"v\",\"tab\\there\":1}");
    CHECK(ser::to_text(std::vector<inv::Nothing>(2)) == "[{},{}]");
}

TEST(char_arrays_and_pointers) {
    CHECK(ser::to_text("hi") == "\"hi\"");
    const char buffer[8] = "ab";
    CHECK(ser::to_text(buffer) == "\"ab\"");
    const char* text = "ptr";
    CHECK(ser::to_text(text) == "\"ptr\"");
    CHECK(ser::to_text(inv::Badge{}) == "{\"code\":\"AB\",\"level\":200,\"delta\":-1}");
    const char* none = nullptr;
    CHECK(ser::to_text(none) == "null");
    CHECK(ser::to_text(std::vector<const char*>{"x", nullptr}) == "[\"x\",null]");
}

TEST_MAIN
