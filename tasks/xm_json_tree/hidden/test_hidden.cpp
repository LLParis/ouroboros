#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "json_parser.hpp"
#include "json_writer.hpp"
#include "mini_test.hpp"

static long error_offset(const std::string& text, std::size_t max_depth = 64) {
    try {
        parse_json(text, max_depth);
    } catch (const ParseError& e) {
        return static_cast<long>(e.offset);
    }
    return -1;
}

static std::string rt(const std::string& text) { return to_json(parse_json(text)); }

TEST(surrogate_pairs_become_one_code_point) {
    CHECK(parse_json("\"\\uD83D\\uDE00\"").string == "\xF0\x9F\x98\x80");
    CHECK(parse_json("\"\\ud834\\udd1e!\"").string == "\xF0\x9D\x84\x9E!");
    CHECK(parse_json("\"\\uD800\\uDC00\"").string == "\xF0\x90\x80\x80");
    CHECK(parse_json("\"\\uDBFF\\uDFFF\"").string == "\xF4\x8F\xBF\xBF");
    CHECK(parse_json("\"\\uD7FF\\uE000\"").string == "\xED\x9F\xBF\xEE\x80\x80");
    CHECK(parse_json("\"\\u20AC\\u20ac\"").string == "\xE2\x82\xAC\xE2\x82\xAC");
}

TEST(lone_surrogates_are_errors) {
    CHECK_EQ(error_offset("\"\\uD83D\""), 0L);
    CHECK_EQ(error_offset("[\"\\uDE00\"]"), 1L);
    CHECK_EQ(error_offset("  \"\\uD83Dx\\uDE00\""), 2L);
    CHECK_EQ(error_offset("\"\\uD83D\\uD83D\""), 0L);
    CHECK_EQ(error_offset("\"\\uD83D\\n\""), 0L);
    CHECK_EQ(error_offset("\"\\uD83D\\u0041\""), 0L);
    CHECK_EQ(error_offset("[1, \"ok\", \"\\uDC00\\uD800\"]"), 10L);
    CHECK_EQ(error_offset("\"\\uD83D"), 0L);
}

TEST(bad_escapes_and_bad_strings) {
    CHECK_EQ(error_offset("\"\\x41\""), 0L);
    CHECK_EQ(error_offset("\"\\u12\""), 0L);
    CHECK_EQ(error_offset("\"\\u12G4\""), 0L);
    CHECK_EQ(error_offset(" \"\\"), 1L);
    CHECK_EQ(error_offset("[\"a\nb\"]"), 1L);
    CHECK_EQ(error_offset(std::string("\"a\0b\"", 5)), 0L);
    CHECK_EQ(error_offset("\"tab\there\""), 0L);
    CHECK_EQ(error_offset("\"\x7F\xC3\xA9\""), -1L);
    Value z = parse_json("\"a\\u0000b\"");
    CHECK_EQ(z.string.size(), std::size_t(3));
    CHECK(z.string == std::string("a\0b", 3));
}

TEST(numbers_that_are_not_json) {
    const char* bad[] = {"01", "-01", "00", "1.", ".5", "+1", "-", "1e", "1e+", "1E-", "0x10", "1.2.3",
                         "1_000", "2.e3", "-.5", "1a", "0.", "0e", "- 1", "1.5e3.2", "1e5x"};
    for (const char* text : bad) {
        CHECK_EQ(error_offset(text), 0L);
        CHECK_EQ(error_offset(std::string("[7, ") + text + "]"), 4L);
    }
    CHECK_EQ(error_offset("1e999"), 0L);
    CHECK_EQ(error_offset("[-1e999]"), 1L);
}

TEST(numbers_that_are_json) {
    CHECK_EQ(parse_json("0").number, 0.0);
    CHECK(std::signbit(parse_json("-0").number));
    CHECK_EQ(parse_json("-0.0").number, 0.0);
    CHECK_EQ(parse_json("0e0").number, 0.0);
    CHECK_EQ(parse_json("0.5").number, 0.5);
    CHECK_EQ(parse_json("10").number, 10.0);
    CHECK_EQ(parse_json("1E2").number, 100.0);
    CHECK_EQ(parse_json("1e-2").number, 0.01);
    CHECK_EQ(parse_json("123456789012").number, 123456789012.0);
    CHECK_EQ(parse_json("1e-999").number, 0.0);
    CHECK_EQ(parse_json("[0,0]").items.size(), std::size_t(2));
    CHECK_EQ(parse_json("[1e2,-3]").items[1].number, -3.0);
    CHECK_EQ(parse_json("{\"a\":0}").find("a")->number, 0.0);
}

TEST(the_depth_limit_is_exact) {
    CHECK_EQ(error_offset("[[1]]", 2), -1L);
    CHECK_EQ(error_offset("[[[1]]]", 2), 2L);
    CHECK_EQ(error_offset("7", 0), -1L);
    CHECK_EQ(error_offset("\"s\"", 0), -1L);
    CHECK_EQ(error_offset("[]", 0), 0L);
    CHECK_EQ(error_offset(" {}", 0), 1L);
    CHECK_EQ(error_offset("{\"a\":{\"b\":[]}}", 3), -1L);
    CHECK_EQ(error_offset("{\"a\":{\"b\":[]}}", 2), 10L);
    CHECK_EQ(error_offset("[1,[2],{\"k\":[3]}]", 2), 12L);
    std::string deep(64, '[');
    deep += std::string(64, ']');
    CHECK_EQ(error_offset(deep), -1L);
    CHECK_EQ(error_offset("[" + deep + "]"), 64L);
    CHECK_EQ(error_offset("[" + deep + "]", 65), -1L);
}

TEST(duplicate_keys_keep_first_position_last_value) {
    Value v = parse_json("{\"a\":1,\"b\":2,\"a\":3,\"c\":4,\"b\":[5]}");
    CHECK_EQ(v.members.size(), std::size_t(3));
    CHECK(v.members[0].first == "a");
    CHECK_EQ(v.members[0].second.number, 3.0);
    CHECK(v.members[1].first == "b");
    CHECK(v.members[1].second.kind == Value::Kind::Array);
    CHECK(v.members[2].first == "c");
    CHECK(to_json(v) == "{\"a\":3,\"b\":[5],\"c\":4}");
    CHECK(rt("{\"\":1,\"\":2}") == "{\"\":2}");
    CHECK(rt("{\"k\":{\"x\":1,\"x\":2},\"k2\":0}") == "{\"k\":{\"x\":2},\"k2\":0}");
    CHECK(rt("{\"\\u0041\":1,\"A\":2}") == "{\"A\":2}");
}

TEST(nothing_may_follow_the_document) {
    CHECK_EQ(error_offset("1 2"), 2L);
    CHECK_EQ(error_offset("{} x"), 3L);
    CHECK_EQ(error_offset("[] ]"), 3L);
    CHECK_EQ(error_offset("null,"), 4L);
    CHECK_EQ(error_offset("\"a\" \"b\""), 4L);
    CHECK_EQ(error_offset("true false"), 5L);
    CHECK_EQ(error_offset("[1]\n\t[2]"), 5L);
    CHECK_EQ(error_offset("{}}"), 2L);
    CHECK_EQ(error_offset("0 \x01"), 2L);
    CHECK_EQ(error_offset(" [1] \r\n\t "), -1L);
}

TEST(grammar_errors_report_the_first_bad_token) {
    CHECK_EQ(error_offset("   "), 3L);
    CHECK_EQ(error_offset("["), 1L);
    CHECK_EQ(error_offset("[1"), 2L);
    CHECK_EQ(error_offset("[1,"), 3L);
    CHECK_EQ(error_offset("[,1]"), 1L);
    CHECK_EQ(error_offset("{"), 1L);
    CHECK_EQ(error_offset("{\"a\""), 4L);
    CHECK_EQ(error_offset("{\"a\":"), 5L);
    CHECK_EQ(error_offset("{\"a\":1,}"), 7L);
    CHECK_EQ(error_offset("{\"a\":1 \"b\":2}"), 7L);
    CHECK_EQ(error_offset("{1:2}"), 1L);
    CHECK_EQ(error_offset("{\"a\":}"), 5L);
    CHECK_EQ(error_offset("{,}"), 1L);
    CHECK_EQ(error_offset("]"), 0L);
    CHECK_EQ(error_offset(":"), 0L);
    CHECK_EQ(error_offset("[1;2]"), 2L);
    CHECK_EQ(error_offset("\xEF\xBB\xBF[]"), 0L);
}

TEST(words_must_match_exactly) {
    CHECK_EQ(error_offset("truex"), 0L);
    CHECK_EQ(error_offset("[nulll]"), 1L);
    CHECK_EQ(error_offset("True"), 0L);
    CHECK_EQ(error_offset("[false_]"), 1L);
    CHECK_EQ(error_offset("[true1]"), 1L);
    CHECK_EQ(error_offset("nul"), 0L);
    CHECK_EQ(error_offset("[true,false,null]"), -1L);
    CHECK_EQ(error_offset("[true false]"), 6L);
    CHECK_EQ(error_offset("NaN"), 0L);
}

TEST(writer_escapes_control_bytes) {
    Value v;
    v.kind = Value::Kind::String;
    v.string = std::string("a\x01" "b\x1F" "c\0d\x7F/", 9);
    CHECK(to_json(v) == "\"a\\u0001b\\u001fc\\u0000d\x7F/\"");
    v.string = "\b\t\n\f\r\"\\\x0B\x1B";
    CHECK(to_json(v) == "\"\\b\\t\\n\\f\\r\\\"\\\\\\u000b\\u001b\"");
    Value obj;
    obj.kind = Value::Kind::Object;
    obj.members.emplace_back(std::string("k\x02"), v);
    CHECK(to_json(obj).substr(0, 11) == "{\"k\\u0002\":");
    CHECK(rt("\"\\u0007\\u00e9\\u001F\"") == "\"\\u0007\xC3\xA9\\u001f\"");
    CHECK(parse_json(to_json(v)).string == v.string);
}

TEST(writer_number_forms) {
    CHECK(rt("-0") == "-0");
    CHECK(rt("-0.0") == "-0");
    CHECK(rt("9007199254740991") == "9007199254740991");
    CHECK(rt("9007199254740992") == "9007199254740992");
    CHECK(rt("-123456789.0") == "-123456789");
    CHECK(rt("1e-7") == "1e-07");
    CHECK(rt("0.30000000000000004") == "0.30000000000000004");
    CHECK(rt("1e21") == "1e+21");
    CHECK(rt("5e-324") == "5e-324");
    CHECK(rt("123.456") == "123.456");
    Value bad;
    bad.kind = Value::Kind::Number;
    bad.number = std::numeric_limits<double>::infinity();
    bool threw = false;
    try { to_json(bad); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    bad.number = std::nan("");
    Value arr;
    arr.kind = Value::Kind::Array;
    arr.items.push_back(bad);
    threw = false;
    try { to_json(arr); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
}

TEST(keys_and_values_do_not_alias) {
    std::string text = "{";
    for (int i = 0; i < 30; ++i) {
        if (i) text += ",";
        std::string key = "key number " + std::to_string(i) + " is long enough to leave the small buffer";
        text += "\"" + key + "\":{\"" + key + " inner\":\"value " + std::string(static_cast<std::size_t>(i * 7), 'v') + "\"}";
    }
    text += "}";
    Value v = parse_json(text);
    CHECK_EQ(v.members.size(), std::size_t(30));
    for (int i = 0; i < 30; ++i) {
        std::string key = "key number " + std::to_string(i) + " is long enough to leave the small buffer";
        CHECK(v.members[i].first == key);
        CHECK(v.members[i].second.members[0].first == key + " inner");
        CHECK_EQ(v.members[i].second.members[0].second.string.size(), static_cast<std::size_t>(6 + i * 7));
    }
}

TEST(round_trips) {
    const char* docs[] = {
        "[]", "{}", "[[],{},[{}]]", "\"\"", "0", "[null,true,false]",
        "{\"a\":{\"b\":{\"c\":[1,2,{\"d\":\"e\"}]}},\"f\":-1.5e-10}",
        "[\"\\\"quoted\\\"\",\"back\\\\slash\",\"sl/ash\",\"\\u00e9\\ud83d\\ude00\"]",
        "[1e300,-1e-300,0.1,100,1e2,12345678901234567890]",
    };
    for (const char* doc : docs) {
        Value once = parse_json(doc);
        std::string text = to_json(once);
        CHECK(to_json(parse_json(text)) == text);
    }
    CHECK(rt(" [ 1 , \"a b\" , { \"k\" : [ ] } ] ") == "[1,\"a b\",{\"k\":[]}]");
    CHECK(rt("[\"sl\\/ash\"]") == "[\"sl/ash\"]");
    CHECK(rt("[12345678901234567890]") == "[12345678901234567168]");
}

TEST_MAIN

