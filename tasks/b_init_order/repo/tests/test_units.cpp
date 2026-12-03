#include <stdexcept>
#include <string>

#include "mini_test.hpp"
#include "units.hpp"

TEST(convert_values) {
    CHECK_EQ(convert(2.0, "h", "min"), 120.0);
    CHECK_EQ(convert(1500.0, "m", "km"), 1.5);
}

TEST(unknown_unit_throws) {
    bool threw = false;
    try {
        factor_of("parsec");
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(calls_are_counted) {
    const int before = convert_calls;
    convert(1.0, "m", "km");
    CHECK_EQ(convert_calls, before + 1);
}

TEST(alias_found) { CHECK(std::string(find_alias("sec")->unit) == "s"); }

TEST(alias_missing_is_the_sentinel) { CHECK(find_alias("nope") == &kNoAlias); }

TEST(default_timeout) { CHECK_EQ(default_timeout_seconds(), 300.0); }

TEST(tickets_count_up) {
    const int first = next_ticket();
    CHECK_EQ(next_ticket(), first + 1);
}

TEST_MAIN
