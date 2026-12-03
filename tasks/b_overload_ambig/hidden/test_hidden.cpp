#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

#include "mini_test.hpp"
#include "row.hpp"

TEST(string_literals_are_text) {
    Row row;
    row.add("north");
    row.add("");
    CHECK(row.cell(0) == "\"north\"");
    CHECK(row.cell(1) == "\"\"");
}

TEST(char_pointers_and_arrays_are_text) {
    const char* pointer = "abc";
    char buffer[] = "xy";
    char* writable = buffer;
    Row row;
    row.add(pointer).add(buffer).add(writable);
    CHECK(row.str() == "\"abc\",\"xy\",\"xy\"");
}

TEST(a_char_is_text) {
    const char letter = 'q';
    Row row;
    row.add('x').add(letter).add('7');
    CHECK(row.str() == "\"x\",\"q\",\"7\"");
}

TEST(every_integer_type_is_a_whole_number) {
    const short small = -3;
    const unsigned short port = 8080;
    const unsigned count = 7u;
    const unsigned long wide = 9ul;
    const long long huge = -5000000000LL;
    const std::size_t size = 42;
    const std::int8_t tiny = -8;
    const std::uint8_t byte = 200;
    Row row;
    row.add(small).add(port).add(count).add(wide).add(huge).add(size).add(tiny).add(byte);
    CHECK(row.str() == "-3,8080,7,9,-5000000000,42,-8,200");
}

TEST(integers_are_exact_over_the_full_range) {
    Row row;
    row.add(std::numeric_limits<std::uint64_t>::max());
    row.add(std::numeric_limits<std::int64_t>::min());
    row.add(std::numeric_limits<unsigned>::max());
    row.add(3000000000u);
    CHECK(row.cell(0) == "18446744073709551615");
    CHECK(row.cell(1) == "-9223372036854775808");
    CHECK(row.cell(2) == "4294967295");
    CHECK(row.cell(3) == "3000000000");
}

TEST(floats_have_two_decimals) {
    const float half = 1.5f;
    Row row;
    row.add(half).add(-0.25f).add(100.0).add(7.0f);
    CHECK(row.str() == "1.50,-0.25,100.00,7.00");
}

TEST(only_bool_is_a_flag) {
    const bool on = true;
    const bool& same = on;
    const int one = 1;
    Row row;
    row.add(3 > 2).add(same).add(!on).add(one).add(0);
    CHECK(row.str() == "yes,yes,no,1,0");
}

TEST(make_row_with_mixed_arguments) {
    const Row row = make_row("a", 'b', 3u, 4.5f, false, std::string_view("sv"));
    CHECK_EQ(row.size(), std::size_t(6));
    CHECK(row.str() == "\"a\",\"b\",3,4.50,no,\"sv\"");
    CHECK(make_row().str() == "");
}

TEST(mixed_chain_and_cells) {
    Row row;
    row.add(1).add("two").add(3.0).add('4').add(true).add(std::string("six"));
    CHECK_EQ(row.size(), std::size_t(6));
    CHECK(row.cell(1) == "\"two\"");
    CHECK(row.cell(3) == "\"4\"");
    CHECK(row.cell(4) == "yes");
    CHECK(row.str() == "1,\"two\",3.00,\"4\",yes,\"six\"");
    bool threw = false;
    try {
        row.cell(6);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
