#include "expr.hpp"
#include "mini_test.hpp"

static int kind_of(const char* text) {
    try {
        evaluate(text);
    } catch (const EvalError& e) {
        return e.kind;
    }
    return -1;
}

TEST(basic_arithmetic) {
    CHECK_EQ(evaluate("1 + 2 * 3"), 7LL);
    CHECK_EQ(evaluate("(1+2)*3"), 9LL);
    CHECK_EQ(evaluate("  42 "), 42LL);
    CHECK_EQ(evaluate("2^10"), 1024LL);
}

TEST(errors_have_kinds) {
    CHECK_EQ(kind_of("1/0"), int(EvalError::DivideByZero));
    CHECK_EQ(kind_of("9223372036854775807 + 1"), int(EvalError::Overflow));
    CHECK_EQ(kind_of("2^-1"), int(EvalError::NegativeExponent));
    CHECK_EQ(kind_of("1 +"), int(EvalError::Syntax));
    CHECK_EQ(kind_of("(1"), int(EvalError::Syntax));
}

TEST(subtraction_chain) { CHECK_EQ(evaluate("10 - 3 - 2"), 5LL); }

TEST(division_chain) { CHECK_EQ(evaluate("100 / 10 / 5"), 2LL); }

TEST(minus_and_power) {
    CHECK_EQ(evaluate("2^3^2"), 512LL);
    CHECK_EQ(evaluate("-2^2"), -4LL);
}

TEST(smallest_value_divided_by_minus_one) {
    CHECK_EQ(evaluate("-9223372036854775807 - 1"), -9223372036854775807LL - 1);
    CHECK_EQ(kind_of("(-9223372036854775807 - 1) / -1"), int(EvalError::Overflow));
}

TEST_MAIN

