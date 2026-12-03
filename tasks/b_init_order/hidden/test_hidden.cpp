#include <stdexcept>
#include <string>

#include "mini_test.hpp"
#include "units.hpp"

double early_convert_value();
double early_factor_value();
double early_timeout_value();
bool early_alias_missing_value();
bool early_alias_found_value();
int early_ticket_value();
int early_calls_value();
int ticket_from_second();
bool missing_alias_from_second();
int calls_seen_by_second();
double convert_from_second(double value);

TEST(convert_during_static_init) {
    CHECK_EQ(early_convert_value(), 1000.0);
    CHECK_EQ(early_factor_value(), 3600.0);
}

TEST(timeout_during_static_init) {
    CHECK_EQ(early_timeout_value(), 300.0);
    CHECK_EQ(default_timeout_seconds(), 300.0);
}

TEST(aliases_during_static_init) {
    CHECK(early_alias_missing_value());
    CHECK(early_alias_found_value());
}

TEST(sentinel_has_one_address) {
    CHECK(find_alias("nope") == &kNoAlias);
    CHECK(missing_alias_from_second());
}

TEST(calls_counted_across_units) {
    CHECK(early_calls_value() >= 1);
    const int before = convert_calls;
    CHECK_EQ(convert_from_second(2.0), 120.0);
    CHECK_EQ(convert_calls, before + 1);
    CHECK_EQ(calls_seen_by_second(), before + 1);
}

TEST(tickets_unique_across_units) {
    const int a = next_ticket();
    const int b = ticket_from_second();
    const int c = preset_ticket();
    const int d = next_ticket();
    CHECK_EQ(b, a + 1);
    CHECK_EQ(c, b + 1);
    CHECK_EQ(d, c + 1);
    CHECK(early_ticket_value() < a);
}

TEST(plain_behavior_stays) {
    CHECK_EQ(convert(3.0, "km", "m"), 3000.0);
    bool threw = false;
    try {
        convert(1.0, "m", "furlong");
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
