#include <string>
#include <vector>

#include "mini_test.hpp"
#include "codec.hpp"
#include "text_codec.hpp"
#include "geometry_codec.hpp"
#include "record.hpp"
#include "settings.hpp"

using wire::from_wire;
using wire::to_wire;

TEST(numbers_have_their_plain_form) {
    CHECK(to_wire(42) == "42");
    CHECK(to_wire(-7L) == "-7");
    CHECK(to_wire(2.5) == "2.5");
    int number = 0;
    CHECK(from_wire("1234", number));
    CHECK_EQ(number, 1234);
    double real = 0.0;
    CHECK(from_wire("-0.25", real));
    CHECK_EQ(real, -0.25);
    CHECK(!from_wire("abc", number));
    CHECK_EQ(number, 1234);
}

TEST(bool_form) {
    CHECK(to_wire(true) == "true");
    CHECK(to_wire(false) == "false");
    bool flag = false;
    CHECK(from_wire("true", flag));
    CHECK(flag);
    CHECK(from_wire("false", flag));
    CHECK(!flag);
}

TEST(text_is_quoted) {
    CHECK(to_wire(std::string("plain")) == "\"plain\"");
    CHECK(to_wire(std::string("say \"hi\"")) == "\"say \\\"hi\\\"\"");
    std::string text;
    CHECK(from_wire("\"a\\\\b\"", text));
    CHECK(text == "a\\b");
    CHECK(!from_wire("no quotes", text));
}

TEST(list_of_numbers) {
    const std::vector<int> numbers = {3, -1, 20};
    CHECK(to_wire(numbers) == "[3,-1,20]");
    std::vector<int> back;
    CHECK(from_wire("[3,-1,20]", back));
    CHECK(back == numbers);
    CHECK(!from_wire("[3,x]", back));
}

TEST(empty_list) {
    CHECK(to_wire(std::vector<int>{}) == "[]");
    std::vector<int> back = {1};
    CHECK(from_wire("[]", back));
    CHECK(back.empty());
    std::vector<std::string> words = {"x"};
    CHECK(from_wire(to_wire(std::vector<std::string>{}), words));
    CHECK(words.empty());
}

TEST(geometry_forms) {
    CHECK(to_wire(geo::Point{3, -4}) == "(3;-4)");
    CHECK(to_wire(geo::Rect{{0, 0}, {640, 480}}) == "(0;0)-(640;480)");
    geo::Rect rect;
    CHECK(from_wire("(-5;2)-(7;9)", rect));
    CHECK(rect == (geo::Rect{{-5, 2}, {7, 9}}));
    CHECK_EQ(geo::width(rect), 12);
}

TEST(kinds) {
    CHECK(std::string(wire::Codec<long>::kind) == "number");
    CHECK(std::string(wire::Codec<bool>::kind) == "bool");
    CHECK(std::string(wire::Codec<std::string>::kind) == "text");
    CHECK(std::string(wire::Codec<std::vector<double>>::kind) == "list");
    CHECK(std::string(wire::Codec<geo::Rect>::kind) == "rect");
}

TEST(record_keeps_forms) {
    wire::Record record;
    record.set("count", 3);
    record.set_text("name", "box");
    record.set_flag("open", true);
    CHECK(record.raw("name") == "\"box\"");
    CHECK(record.dump() == "count=3\nname=\"box\"\nopen=true\n");
    int count = 0;
    CHECK(record.get("count", count));
    CHECK_EQ(count, 3);
    bool open = false;
    CHECK(!record.get("name", open));
    CHECK(!record.get("missing", count));
}

TEST(settings_survive_save_and_restore) {
    app::Settings settings;
    settings.title = "Main window";
    settings.fullscreen = true;
    settings.volume = 7;
    settings.gamma = 2.25;
    settings.recent = {"a.txt", "b.txt"};
    settings.window = {{10, 20}, {650, 500}};
    settings.marks = {{1, 2}, {3, 4}};
    app::Settings back;
    CHECK(app::restore(app::save(settings), back));
    CHECK(back == settings);
}

TEST_MAIN
