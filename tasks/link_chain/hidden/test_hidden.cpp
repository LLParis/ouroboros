#include <string>

#include "cmath_util.h"
#include "mini_test.hpp"
#include "report.hpp"
#include "stack.hpp"

int version_from_second_unit();

struct Point {
    int x;
    int y;
};

TEST(stack_string) {
    Stack<std::string> s;
    s.push("a");
    s.push("b");
    CHECK(s.pop() == "b");
}

TEST(stack_user_type) {
    Stack<Point> s;
    s.push({1, 2});
    CHECK_EQ(s.pop().y, 2);
}

TEST(stack_pop_empty_throws) {
    Stack<double> s;
    bool threw = false;
    try {
        s.pop();
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(version_value) { CHECK_EQ(version_from_second_unit(), 3); }

TEST(report_low_clamp) { CHECK(report_percent(-5) == "0%"); }

TEST_MAIN
