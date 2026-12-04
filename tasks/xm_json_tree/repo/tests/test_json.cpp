#include <string>

#include "json_parser.hpp"
#include "json_writer.hpp"
#include "mini_test.hpp"

static long error_offset(const std::string& text) {
    try {
        parse_json(text);
    } catch (const ParseError& e) {
        return static_cast<long>(e.offset);
    }
    return -1;
}

TEST(scalars) {
    CHECK(parse_json("null").kind == Value::Kind::Null);
    Value t = parse_json("true"), f = parse_json(" false ");
    CHECK(t.kind == Value::Kind::Bool && t.boolean);
    CHECK(f.kind == Value::Kind::Bool && !f.boolean);
    Value n = parse_json("42");
    CHECK(n.kind == Value::Kind::Number);
    CHECK_EQ(n.number, 42.0);
}

TEST(numbers_with_fraction_and_exponent) {
    CHECK_EQ(parse_json("-12.5").number, -12.5);
    CHECK_EQ(parse_json("0.25").number, 0.25);
    CHECK_EQ(parse_json("1e3").number, 1000.0);
    CHECK_EQ(parse_json("2.5E-1").number, 0.25);
    CHECK_EQ(parse_json("-1e+2").number, -100.0);
}

TEST(strings_and_escapes) {
    CHECK(parse_json("\"hello\"").string == "hello");
    CHECK(parse_json("\"a\\\"b\\\\c\\/d\"").string == "a\"b\\c/d");
    CHECK(parse_json("\"line\\nbreak\\ttab\"").string == "line\nbreak\ttab");
    CHECK(parse_json("\"caf\\u00e9\"").string == "caf\xC3\xA9");
    CHECK(parse_json("\"\"").string.empty());
}

TEST(arrays) {
    Value v = parse_json("[1, [2, 3], [], \"x\"]");
    CHECK(v.kind == Value::Kind::Array);
    CHECK_EQ(v.items.size(), std::size_t(4));
    CHECK_EQ(v.items[1].items[1].number, 3.0);
    CHECK(v.items[2].items.empty());
    CHECK(v.items[3].string == "x");
    CHECK(parse_json("[]").items.empty());
}

TEST(objects) {
    Value v = parse_json("{\"name\": \"Ada Lovelace, analyst\", \"born\": 1815, \"tags\": [\"math\", \"engine\"]}");
    CHECK(v.kind == Value::Kind::Object);
    CHECK_EQ(v.members.size(), std::size_t(3));
    CHECK(v.members[0].first == "name");
    CHECK(v.members[2].first == "tags");
    CHECK(v.find("name") != nullptr);
    CHECK(v.find("name")->string == "Ada Lovelace, analyst");
    CHECK_EQ(v.find("born")->number, 1815.0);
    CHECK(v.find("tags")->items[1].string == "engine");
    CHECK(v.find("missing") == nullptr);
}

TEST(nested_objects_keep_their_keys) {
    Value v = parse_json("{\"outer key with a long name\": {\"inner key with a long name\": \"a value that is long enough to matter\"}}");
    CHECK(v.members[0].first == "outer key with a long name");
    const Value* inner = v.find("outer key with a long name");
    CHECK(inner != nullptr);
    CHECK(inner->members[0].first == "inner key with a long name");
    CHECK(inner->members[0].second.string == "a value that is long enough to matter");
}

TEST(errors_carry_an_offset) {
    CHECK_EQ(error_offset(""), 0L);
    CHECK_EQ(error_offset("[1,]"), 3L);
    CHECK_EQ(error_offset("[1 2]"), 3L);
    CHECK_EQ(error_offset("{\"a\" 1}"), 5L);
    CHECK_EQ(error_offset("  nul"), 2L);
    CHECK_EQ(error_offset("[\"open"), 1L);
    CHECK_EQ(error_offset("[1, 2]"), -1L);
}

TEST(writer_is_compact) {
    Value v = parse_json(" { \"a\" : [ 1 , 2.5 , true , null ] , \"b\" : \"x\\ny\" } ");
    CHECK(to_json(v) == "{\"a\":[1,2.5,true,null],\"b\":\"x\\ny\"}");
    CHECK(to_json(parse_json("[]")) == "[]");
    CHECK(to_json(parse_json("{}")) == "{}");
}

TEST(writer_numbers) {
    CHECK(to_json(parse_json("1e3")) == "1000");
    CHECK(to_json(parse_json("-7")) == "-7");
    CHECK(to_json(parse_json("0.1")) == "0.1");
    CHECK(to_json(parse_json("1e15")) == "1000000000000000");
    CHECK(to_json(parse_json("1.5e300")) == "1.5e+300");
}

TEST_MAIN

