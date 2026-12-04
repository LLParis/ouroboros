#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "geometry_codec.hpp"
#include "settings.hpp"
#include "mini_test.hpp"

using wire::from_wire;
using wire::to_wire;

std::string codec_only_forms();
bool codec_only_reads(const std::string& text, std::vector<std::string>& out);
std::string text_first_forms();
std::string geometry_only_forms();
bool geometry_only_reads(const std::string& text, std::vector<geo::Rect>& out);
std::string record_only_dump();

template <class T>
bool comes_back(const T& value) {
    T back{};
    return from_wire(to_wire(value), back) && back == value;
}

TEST(every_unit_has_the_same_codecs) {
    CHECK(codec_only_forms() == "\"a\\\"b\"true[\"x\",\"y\"][true,false]");
    CHECK(text_first_forms() == "[1,2]false\"q\"");
    CHECK(geometry_only_forms() == "(1;2)-(3;4)[(5;6),(-7;8)]");
    CHECK(record_only_dump() == "f=false\nlist=[\"a,b\",\"c\"]\nn=-3\nt=\"two\\nlines\"\n");
    std::vector<std::string> words;
    CHECK(codec_only_reads("[\"p\",\"q\"]", words));
    CHECK(words == (std::vector<std::string>{"p", "q"}));
    std::vector<geo::Rect> rects;
    CHECK(geometry_only_reads("[(0;0)-(1;1),(2;2)-(3;3)]", rects));
    CHECK_EQ(rects.size(), std::size_t(2));
    CHECK(rects[1] == (geo::Rect{{2, 2}, {3, 3}}));
}

TEST(character_types_are_numbers) {
    CHECK(to_wire('A') == "65");
    CHECK(to_wire(static_cast<signed char>(-5)) == "-5");
    CHECK(to_wire(static_cast<std::uint8_t>(200)) == "200");
    CHECK(to_wire(std::vector<char>{'a', 'b'}) == "[97,98]");
    char letter = 0;
    CHECK(from_wire("66", letter));
    CHECK_EQ(letter, 'B');
    std::uint8_t byte = 1;
    CHECK(!from_wire("300", byte));
    CHECK(!from_wire("-1", byte));
    CHECK_EQ(static_cast<int>(byte), 1);
    CHECK(comes_back(static_cast<char>(10)));
    CHECK(comes_back(std::numeric_limits<long long>::min()));
    CHECK(comes_back(std::numeric_limits<unsigned long long>::max()));
}

TEST(floating_point_comes_back_exactly) {
    CHECK(comes_back(0.1));
    CHECK(comes_back(1.0 / 3.0));
    CHECK(comes_back(123456789.123456789));
    CHECK(comes_back(-2.5e17));
    CHECK(comes_back(1e-300));
    CHECK(comes_back(std::numeric_limits<double>::max()));
    CHECK(comes_back(0.1f));
    CHECK(comes_back(16777217.0));
    CHECK(comes_back(std::vector<double>{0.3, 2.0 / 3.0, 1e22}));
}

TEST(numbers_must_fill_the_whole_text) {
    int number = 5;
    CHECK(!from_wire("12x", number));
    CHECK(!from_wire("12 ", number));
    CHECK(!from_wire(" 12", number));
    CHECK(!from_wire("+12", number));
    CHECK(!from_wire("", number));
    CHECK(!from_wire("1.5", number));
    CHECK(!from_wire("99999999999", number));
    CHECK_EQ(number, 5);
    double real = 0.5;
    CHECK(!from_wire("1.5x", real));
    CHECK(!from_wire("", real));
    CHECK(!from_wire("1.5 ", real));
    CHECK_EQ(real, 0.5);
    geo::Point point{1, 1};
    CHECK(!from_wire("(2;3x)", point));
    CHECK(!from_wire("(2 ;3)", point));
    CHECK(point == (geo::Point{1, 1}));
    std::vector<int> list = {9};
    CHECK(!from_wire("[1,2 ,3]", list));
    CHECK(list == std::vector<int>{9});
}

TEST(bool_accepts_two_texts_only) {
    bool flag = true;
    CHECK(!from_wire("TRUE", flag));
    CHECK(!from_wire("1", flag));
    CHECK(!from_wire("", flag));
    CHECK(!from_wire("false ", flag));
    CHECK(flag);
}

TEST(text_has_no_line_breaks) {
    const std::string text = "first\nsecond\n\n";
    const std::string form = to_wire(text);
    CHECK(form.find('\n') == std::string::npos);
    CHECK(form == "\"first\\nsecond\\n\\n\"");
    CHECK(comes_back(text));
    CHECK(comes_back(std::string("back\\slash and n: \\n and \"quote\"")));
    CHECK(comes_back(std::string("")));
    CHECK(to_wire(std::vector<std::string>{"a\nb"}).find('\n') == std::string::npos);
}

TEST(text_decode_is_strict) {
    std::string text = "keep";
    CHECK(!from_wire("\"open", text));
    CHECK(!from_wire("\"", text));
    CHECK(!from_wire("\"a\"b\"", text));
    CHECK(!from_wire("\"bad \\q escape\"", text));
    CHECK(!from_wire("\"ends in escape\\\"", text));
    CHECK(text == "keep");
    CHECK(from_wire("\"\"", text));
    CHECK(text.empty());
}

TEST(lists_of_awkward_text) {
    CHECK(comes_back(std::vector<std::string>{"a,b", "c"}));
    CHECK(comes_back(std::vector<std::string>{"]", "[", ",", ""}));
    CHECK(comes_back(std::vector<std::string>{"quote \" then, comma", "back\\", "x"}));
    CHECK(comes_back(std::vector<std::string>{""}));
    CHECK(to_wire(std::vector<std::string>{"a,b", "c"}) == "[\"a,b\",\"c\"]");
    std::vector<std::string> words;
    CHECK(from_wire("[\"1,2\",\"3\"]", words));
    CHECK_EQ(words.size(), std::size_t(2));
    CHECK(words[0] == "1,2");
}

TEST(lists_inside_lists) {
    const std::vector<std::vector<int>> rows = {{1, 2}, {}, {3}};
    CHECK(to_wire(rows) == "[[1,2],[],[3]]");
    CHECK(comes_back(rows));
    CHECK(comes_back(std::vector<std::vector<std::string>>{{"a,b", "]"}, {}, {"c"}}));
    CHECK(comes_back(std::vector<std::vector<std::vector<int>>>{{{1}, {2, 3}}, {{}}}));
    CHECK(comes_back(std::vector<geo::Point>{{1, 2}, {-3, 4}}));
    CHECK(comes_back(std::vector<bool>{true, false, true}));
}

TEST(refused_list_leaves_out_alone) {
    std::vector<std::string> words = {"keep"};
    CHECK(!from_wire("[\"a\",b]", words));
    CHECK(!from_wire("[\"a\"", words));
    CHECK(!from_wire("\"a\"]", words));
    CHECK(!from_wire("[\"a\",]", words));
    CHECK(!from_wire("", words));
    CHECK(words == std::vector<std::string>{"keep"});
    std::vector<std::vector<int>> rows = {{7}};
    CHECK(!from_wire("[[1,2],[3,x]]", rows));
    CHECK(rows == (std::vector<std::vector<int>>{{7}}));
}

TEST(geometry_decode_is_strict) {
    geo::Rect rect{{1, 1}, {2, 2}};
    CHECK(!from_wire("(1;2)-(3;4", rect));
    CHECK(!from_wire("(1;2)(3;4)", rect));
    CHECK(!from_wire("(1;2)-(3;)", rect));
    CHECK(!from_wire("1;2", rect));
    CHECK(rect == (geo::Rect{{1, 1}, {2, 2}}));
    CHECK(comes_back(geo::Rect{{-10, -20}, {-1, -2}}));
}

TEST(record_with_awkward_values_reloads) {
    wire::Record record;
    record.set_text("note", "line one\nline two=x");
    record.set("tags", std::vector<std::string>{"a=b", "c,d", "e\nf"});
    record.set("grid", std::vector<std::vector<int>>{{1, 2}, {3}});
    const std::string dump = record.dump();
    wire::Record again;
    CHECK(again.load(dump));
    CHECK_EQ(again.size(), std::size_t(3));
    std::string note;
    CHECK(again.get("note", note));
    CHECK(note == "line one\nline two=x");
    std::vector<std::string> tags;
    CHECK(again.get("tags", tags));
    CHECK(tags == (std::vector<std::string>{"a=b", "c,d", "e\nf"}));
    CHECK(again.dump() == dump);
}

TEST(settings_with_awkward_values_survive) {
    app::Settings settings;
    settings.title = "Title, with \"quotes\"\nand a second line";
    settings.fullscreen = true;
    settings.volume = -3;
    settings.gamma = 0.1 + 0.2;
    settings.recent = {"C:\\dir\\a,b.txt", "[x]", ""};
    settings.window = {{-10, -20}, {1900, 1060}};
    settings.marks = {};
    app::Settings back;
    back.volume = 99;
    CHECK(app::restore(app::save(settings), back));
    CHECK(back == settings);
    CHECK(back.gamma == settings.gamma);
    app::Settings untouched;
    untouched.volume = 4;
    CHECK(!app::restore("title=\"x\"\nvolume=1\n", untouched));
    CHECK_EQ(untouched.volume, 4);
}

TEST_MAIN
