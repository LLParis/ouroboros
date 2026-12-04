#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>

#include "config.hpp"
#include "info.hpp"
#include "mini_test.hpp"
#include "tally.hpp"

TEST(generated_constants) {
    CHECK(std::string_view(cfg::app_name) == "tally");
    CHECK_EQ(cfg::version_major, 2);
    CHECK_EQ(cfg::version_minor, 7);
    CHECK_EQ(cfg::max_items, 64);
    CHECK_EQ(cfg::separator, ',');
    CHECK((std::is_same_v<decltype(cfg::max_items), const int>));
    CHECK((std::is_same_v<decltype(cfg::separator), const char>));
}

TEST(capacity_is_max_items) {
    tally::Counter c;
    CHECK_EQ(c.capacity(), static_cast<std::size_t>(cfg::max_items));
    for (int i = 0; i < cfg::max_items; ++i) {
        CHECK(c.add_line("n" + std::to_string(i) + cfg::separator + "1"));
    }
    CHECK(!c.add_line(std::string("extra") + cfg::separator + "1"));
    CHECK(c.add_line(std::string("n0") + cfg::separator + "4"));
    CHECK_EQ(c.total("n0"), 5L);
    CHECK_EQ(c.size(), static_cast<std::size_t>(cfg::max_items));
}

TEST(info_line_names_the_build) { CHECK(tally::info_line() == "tally 2.7 mode=plain"); }

TEST_MAIN
