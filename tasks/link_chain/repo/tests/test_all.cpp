#include "cmath_util.h"
#include "mini_test.hpp"
#include "report.hpp"
#include "stack.hpp"

int version_from_other_unit();

TEST(clamp_works) { CHECK_EQ(clamp_int(5, 0, 3), 3); }

TEST(stack_int) {
    Stack<int> s;
    s.push(4);
    s.push(5);
    CHECK_EQ(s.pop(), 5);
    CHECK_EQ(s.size(), std::size_t(1));
}

TEST(report_clamps) { CHECK(report_percent(250) == "100%"); }

TEST(version_is_shared) { CHECK_EQ(version_from_other_unit(), report_version()); }

TEST_MAIN
