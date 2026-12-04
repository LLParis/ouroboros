#include <string>

#include "builder.hpp"
#include "expr.hpp"
#include "mini_test.hpp"
#include "ops.hpp"
#include "parse.hpp"

static double value_of(const std::string& text, const Env& env = {}) { return evaluate(*parse(text), env); }

static std::string reprinted(const std::string& text) { return to_text(*parse(text)); }

static std::string simpler(const std::string& text) { return to_text(*simplify(*parse(text))); }

TEST(arithmetic) {
    CHECK_EQ(value_of("1 + 2 * 3"), 7.0);
    CHECK_EQ(value_of("(1 + 2) * 3"), 9.0);
    CHECK_EQ(value_of("10 / 4"), 2.5);
    CHECK_EQ(value_of("2^10"), 1024.0);
    CHECK_EQ(value_of("7 - 2 - 1"), 4.0);
    CHECK_EQ(value_of("24 / 4 / 3"), 2.0);
}

TEST(names_take_values_from_the_environment) {
    CHECK_EQ(value_of("x * y + 1", Env{{"x", 3}, {"y", 4}}), 13.0);
    CHECK_EQ(value_of("rate_2 * 2", Env{{"rate_2", 0.25}}), 0.5);
    bool threw = false;
    try {
        value_of("x + missing", Env{{"x", 1}});
    } catch (const EvalError&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(unary_minus) {
    CHECK_EQ(value_of("-x + 3", Env{{"x", 5}}), -2.0);
    CHECK_EQ(value_of("-(2 + 3)"), -5.0);
    CHECK_EQ(value_of("4 * -2"), -8.0);
    CHECK_EQ(value_of("--7"), 7.0);
}

TEST(trees_have_the_expected_shape) {
    const Ptr tree = parse("1 + 2 * x");
    const Ptr built = bin('+', num(1), bin('*', num(2), var("x")));
    CHECK(same(*tree, *built));
    CHECK(!same(*tree, *parse("(1 + 2) * x")));
    CHECK(same(*parse("a - b - c"), *bin('-', bin('-', var("a"), var("b")), var("c"))));
    const Ptr copy = tree->clone();
    CHECK(copy.get() != tree.get());
    CHECK(same(*copy, *tree));
}

TEST(text_of_a_tree) {
    CHECK(reprinted("1+2*3") == "1 + 2 * 3");
    CHECK(reprinted("(1 + 2) * 3") == "(1 + 2) * 3");
    CHECK(reprinted("a ^ b") == "a^b");
    CHECK(reprinted("- a") == "-a");
    CHECK(reprinted("x / (y + 1)") == "x / (y + 1)");
    CHECK(reprinted("2.50 * (x)") == "2.5 * x");
}

TEST(parse_errors_carry_a_position) {
    std::size_t at = 99;
    try {
        parse("1 +");
    } catch (const ParseError& error) {
        at = error.position();
    }
    CHECK_EQ(at, std::size_t(3));
    at = 99;
    try {
        parse("(1 + 2");
    } catch (const ParseError& error) {
        at = error.position();
    }
    CHECK_EQ(at, std::size_t(6));
    at = 99;
    try {
        parse("");
    } catch (const ParseError& error) {
        at = error.position();
    }
    CHECK_EQ(at, std::size_t(0));
}

TEST(simplify_folds_constants) {
    CHECK(simpler("2 * 3 + x") == "6 + x");
    CHECK(simpler("x * (2 - 1)") == "x");
    CHECK(simpler("(1 + 2) * (4 - 1)") == "9");
    CHECK(simpler("x + y") == "x + y");
}

TEST(simplify_drops_neutral_operands) {
    CHECK(simpler("x + 0") == "x");
    CHECK(simpler("1 * x") == "x");
    CHECK(simpler("(x + 0) * (y * 1)") == "x * y");
}

TEST(simplify_leaves_its_argument_alone) {
    const Ptr tree = parse("x + (3 - 3) * 1");
    const Ptr before = tree->clone();
    const Ptr result = simplify(*tree);
    CHECK(same(*tree, *before));
    CHECK(to_text(*tree) == "x + (3 - 3) * 1");
    CHECK(to_text(*result) == "x");
}

TEST_MAIN
