#include <cstddef>
#include <string>
#include <string_view>

#include "mini_test.hpp"
#include "row.hpp"

TEST(whole_numbers) {
    Row row;
    row.add(5);
    row.add(-12);
    CHECK(row.cell(0) == "5");
    CHECK(row.cell(1) == "-12");
}

TEST(long_values) {
    const long big = 5000000000L;
    Row row;
    row.add(big);
    CHECK(row.str() == "5000000000");
}

TEST(decimals) {
    Row row;
    row.add(2.5);
    row.add(3.14159);
    CHECK(row.cell(0) == "2.50");
    CHECK(row.cell(1) == "3.14");
}

TEST(flags) {
    Row row;
    row.add(true);
    row.add(false);
    CHECK(row.str() == "yes,no");
}

TEST(text_from_strings) {
    const std::string north = "north";
    Row row;
    row.add(north);
    row.add(std::string_view("south"));
    CHECK(row.cell(0) == "\"north\"");
    CHECK(row.cell(1) == "\"south\"");
}

TEST(chained_adds) {
    Row row;
    row.add(1).add(2.0).add(std::string("x"));
    CHECK_EQ(row.size(), std::size_t(3));
    CHECK(row.str() == "1,2.00,\"x\"");
}

TEST(make_row_adds_each_argument) {
    const Row row = make_row(7, 1.5, true, std::string("id"));
    CHECK(row.str() == "7,1.50,yes,\"id\"");
}

TEST_MAIN
