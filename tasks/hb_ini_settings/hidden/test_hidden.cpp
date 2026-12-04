#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "ini.hpp"
#include "mini_test.hpp"
#include "schema.hpp"
#include "server_config.hpp"
#include "settings.hpp"

using Lines = std::vector<std::string>;

static int error_line(const std::string& text) {
    try {
        parse_ini(text);
    } catch (const ParseError& error) {
        return error.line();
    }
    return 0;
}

static std::string value_in(const std::string& text) { return parse_ini(text).sections[0].entries.at(0).value; }

static Settings from(const std::string& text) { return Settings(parse_ini(text)); }

// "" when fn throws no SettingsError, otherwise its message.
template <typename Fn>
static std::string settings_error(Fn fn) {
    try {
        fn();
    } catch (const SettingsError& error) {
        return std::string("!") + error.what();
    }
    return "";
}

template <typename T>
static bool unreadable(const std::string& value) {
    const Settings settings = from("v = \"" + value + "\"\n");
    return !settings_error([&] { settings.get<T>("v"); }).empty();
}

template <typename T>
static T read(const std::string& value) {
    return from("v = \"" + value + "\"\n").get<T>("v");
}

TEST(a_key_occurs_once_in_its_section) {
    CHECK_EQ(error_line("a = 1\nb = 2\na = 3\n"), 3);
    CHECK_EQ(error_line("[s]\nk = 1\n[t]\nk = 2\n"), 0);
    CHECK_EQ(error_line("[s]\nk = 1\n[t]\nx = 2\n[s]\ny = 3\nk = 4\n"), 7);
    CHECK_EQ(error_line("k = 1\n[s]\nk = 1\n"), 0);
}

TEST(a_repeated_header_continues_its_section) {
    const Document document = parse_ini("top = 1\n[b]\nx = 1\n[a]\ny = 2\n[b]\nz = 3\n");
    CHECK_EQ(document.sections.size(), std::size_t(3));
    CHECK(document.sections[1].name == "b");
    CHECK(document.sections[2].name == "a");
    CHECK_EQ(document.sections[1].entries.size(), std::size_t(2));
    CHECK(document.sections[1].entries[1].key == "z");
    CHECK_EQ(document.sections[1].entries[1].line, 7);
    CHECK(parse_ini("[only]\nk = v\n").sections[0].name == "");
}

TEST(comment_marks_inside_a_value_belong_to_it) {
    CHECK(value_in("url = http://host/#top\n") == "http://host/#top");
    CHECK(value_in("pair = a;b\n") == "a;b");
    CHECK(value_in("pair = a ;b\n") == "a");
    CHECK(value_in("pair = a\t# b\n") == "a");
    CHECK(value_in("color = #fff\n") == "");
    CHECK(value_in("mix = x#y ; z#w\n") == "x#y");
}

TEST(quoted_values_are_taken_as_written) {
    CHECK(value_in("q = \"  two  spaces ; # kept \"\n") == "  two  spaces ; # kept ");
    CHECK(value_in("q = \"\"\n") == "");
    CHECK(value_in("q = \"v\"   # why\n") == "v");
    CHECK_EQ(error_line("ok = 1\nq = \"never closed\n"), 2);
    CHECK_EQ(error_line("q = \"closed\" then more\n"), 1);
}

TEST(malformed_lines_are_errors) {
    CHECK_EQ(error_line("a = 1\n[]\n"), 2);
    CHECK_EQ(error_line("\n\n = value\n"), 3);
    CHECK_EQ(error_line("[open\n"), 1);
    CHECK_EQ(error_line("[a] b\n"), 1);
    CHECK_EQ(error_line("[ spaced name ]  ; fine\nk=v\n"), 0);
    CHECK(parse_ini("[ spaced name ]\nk=v\n").sections[1].name == "spaced name");
}

TEST(references_nest_to_any_depth) {
    const Settings settings = from("a = <${b}>\nb = ${c}-${c}\nc = ${d.e}\n[d]\ne = x\n");
    CHECK(settings.text("a") == "<x-x>");
    CHECK(settings.get<std::string>("b") == "x-x");
    const Settings numbers = from("base = 40\nport = ${base}${digit}\ndigit = ${two}\ntwo = 2\n");
    CHECK_EQ(numbers.get<int>("port"), 402);
}

TEST(a_setting_cannot_need_its_own_text) {
    const Settings loop = from("a = ${b}\nb = 1${c}\nc = ${a}\nfree = ok\n");
    const std::string message = settings_error([&] { loop.text("a"); });
    CHECK(!message.empty());
    CHECK(message.find("'a'") != std::string::npos || message.find("'b'") != std::string::npos ||
          message.find("'c'") != std::string::npos || message.find("a") != std::string::npos);
    CHECK(!settings_error([&] { loop.get<int>("b"); }).empty());
    CHECK(loop.text("free") == "ok");
    const Settings self = from("me = again ${me}\n");
    CHECK(!settings_error([&] { self.text("me"); }).empty());
    const Settings twice = from("a = ${b}${b}\nb = ${c}\nc = z\n");
    CHECK(twice.text("a") == "zz");
}

TEST(broken_references_are_errors) {
    const Settings settings = from("a = ${nowhere.key}\nb = ${open\nc = fine\n");
    CHECK(settings_error([&] { settings.text("a"); }).find("nowhere.key") != std::string::npos);
    CHECK(!settings_error([&] { settings.text("b"); }).empty());
    CHECK(settings_error([&] { settings.text("c"); }).empty());
    CHECK(settings_error([&] { settings.text("d"); }).find("d") != std::string::npos);
}

TEST(dollars) {
    const Settings settings = from("a = $$\nb = $${c}\nc = 100$\nd = $x $ y\ne = $$$$${c}\n");
    CHECK(settings.text("a") == "$");
    CHECK(settings.text("b") == "${c}");
    CHECK(settings.text("c") == "100$");
    CHECK(settings.text("d") == "$x $ y");
    CHECK(settings.text("e") == "$$100$");
}

TEST(integers_must_fit_their_type) {
    CHECK(unreadable<std::uint8_t>("256"));
    CHECK_EQ(static_cast<int>(read<std::uint8_t>("255")), 255);
    CHECK(unreadable<std::int8_t>("-129"));
    CHECK_EQ(static_cast<int>(read<std::int8_t>("-128")), -128);
    CHECK(unreadable<int>("2147483648"));
    CHECK_EQ(read<int>("-2147483648"), std::numeric_limits<int>::min());
    CHECK(unreadable<unsigned>("-1"));
    CHECK_EQ(read<unsigned>("-0"), 0u);
    CHECK(unreadable<std::uint16_t>("70000"));
    CHECK_EQ(read<std::uint64_t>("18446744073709551615"), std::numeric_limits<std::uint64_t>::max());
    CHECK(unreadable<std::uint64_t>("18446744073709551616"));
    CHECK(unreadable<long long>("9223372036854775808"));
    CHECK_EQ(read<long long>("-9223372036854775808"), std::numeric_limits<long long>::min());
    CHECK_EQ(read<short>("+123"), short(123));
}

TEST(the_whole_text_is_the_value) {
    CHECK(unreadable<int>("12abc"));
    CHECK(unreadable<int>(""));
    CHECK(unreadable<int>(" 12"));
    CHECK(unreadable<int>("1.5"));
    CHECK(unreadable<int>("-"));
    CHECK(unreadable<double>("1.5x"));
    CHECK(unreadable<double>(""));
    CHECK(unreadable<double>(" 2"));
    CHECK_EQ(read<double>("1e3"), 1000.0);
    CHECK_EQ(read<double>("-0.25"), -0.25);
    CHECK(read<std::string>(" as is ") == " as is ");
}

TEST(flags_in_any_letter_case) {
    for (const char* word : {"true", "TRUE", "Yes", "oN", "1"}) CHECK(read<bool>(word));
    for (const char* word : {"false", "No", "OFF", "0"}) CHECK(!read<bool>(word));
    CHECK(unreadable<bool>("2"));
    CHECK(unreadable<bool>("maybe"));
    CHECK(unreadable<bool>(""));
}

TEST(get_or_covers_absence_and_nothing_else) {
    const Settings settings = from("count = many\nflag = perhaps\nref = ${gone}\nsize = 7\n");
    CHECK_EQ(settings.get_or<int>("absent", 5), 5);
    CHECK(settings.get_or<std::string>("absent", "fallback") == "fallback");
    CHECK_EQ(settings.get_or<int>("size", 5), 7);
    CHECK(!settings_error([&] { settings.get_or<int>("count", 5); }).empty());
    CHECK(!settings_error([&] { settings.get_or<bool>("flag", true); }).empty());
    CHECK(!settings_error([&] { settings.get_or<std::string>("ref", "x"); }).empty());
    CHECK(!settings_error([&] { load_server(from("[server]\nport = 80\nworkers = lots\n")); }).empty());
    CHECK(!settings_error([&] { load_server(from("[server]\nport = 70000\n")); }).empty());
    CHECK(!settings_error([&] { load_server(from("[server]\nhost = h\n")); }).empty());
}

TEST(every_problem_is_reported) {
    const Settings settings = from(
        "debug = 1\n"
        "[server]\n"
        "port = 0\n"
        "host = ${site.name}\n"
        "workers = four\n"
        "tls = on\n"
        "colour = blue\n"
        "[extra]\n"
        "note = hello\n");
    CHECK(check(settings, server_rules()) ==
          (Lines{"debug: unknown", "extra.note: unknown", "server.colour: unknown", "server.host: unresolved",
                 "server.port: out of range", "server.workers: not an integer"}));
    const Settings tidy = from("[server]\nport = 65535\nworkers = 64\ntimeout = 1e-3\nhost = \"\"\n");
    CHECK(check(tidy, server_rules()).empty());
    CHECK(check(from(""), server_rules()) == Lines{"server.port: missing"});
    CHECK(check(from("[server]\nport = 99999999999999999999\n"), server_rules()) ==
          Lines{"server.port: not an integer"});
}

TEST_MAIN
