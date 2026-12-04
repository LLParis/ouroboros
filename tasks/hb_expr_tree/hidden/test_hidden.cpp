#include <cmath>
#include <string>
#include <vector>

#include "builder.hpp"
#include "expr.hpp"
#include "mini_test.hpp"
#include "ops.hpp"
#include "parse.hpp"

static double value_of(const std::string& text, const Env& env = {}) { return evaluate(*parse(text), env); }

static std::string reprinted(const std::string& text) { return to_text(*parse(text)); }

static std::string simpler(const std::string& text) { return to_text(*simplify(*parse(text))); }

static long error_at(const std::string& text) {
    try {
        parse(text);
    } catch (const ParseError& error) {
        return static_cast<long>(error.position());
    }
    return -1;
}

static bool fails(const std::string& text, const Env& env = {}) {
    try {
        value_of(text, env);
    } catch (const EvalError&) {
        return true;
    }
    return false;
}

// Counts the nodes of each kind, to check that every node is visited.
class Census : public Visitor {
public:
    int numbers = 0;
    int names = 0;
    int minus = 0;
    int binary = 0;
    void visit(const Num&) override { ++numbers; }
    void visit(const Var&) override { ++names; }
    void visit(const Unary& node) override {
        ++minus;
        node.operand->accept(*this);
    }
    void visit(const Binary& node) override {
        ++binary;
        node.left->accept(*this);
        node.right->accept(*this);
    }
};

TEST(power_groups_from_the_right) {
    CHECK_EQ(value_of("2^3^2"), 512.0);
    CHECK_EQ(value_of("(2^3)^2"), 64.0);
    CHECK(same(*parse("a^b^c"), *bin('^', var("a"), bin('^', var("b"), var("c")))));
    CHECK(same(*parse("a^b^c^d"), *bin('^', var("a"), bin('^', var("b"), bin('^', var("c"), var("d"))))));
}

TEST(unary_minus_binds_weaker_than_power) {
    CHECK_EQ(value_of("-2^2"), -4.0);
    CHECK_EQ(value_of("(-2)^2"), 4.0);
    CHECK_EQ(value_of("3 - -2^2"), 7.0);
    CHECK(same(*parse("-a^b"), *neg(bin('^', var("a"), var("b")))));
    CHECK(same(*parse("-a * b"), *bin('*', neg(var("a")), var("b"))));
    CHECK(same(*parse("--a^b"), *neg(neg(bin('^', var("a"), var("b"))))));
}

TEST(an_exponent_may_be_negated) {
    CHECK_EQ(value_of("2^-1"), 0.5);
    CHECK_EQ(value_of("2^--2"), 4.0);
    CHECK_EQ(value_of("4^-x", Env{{"x", 0.5}}), 0.5);
    CHECK(same(*parse("a^-b"), *bin('^', var("a"), neg(var("b")))));
    CHECK(same(*parse("a * b^-c"), *bin('*', var("a"), bin('^', var("b"), neg(var("c"))))));
}

TEST(the_whole_text_is_one_formula) {
    CHECK_EQ(error_at("1 2"), 2L);
    CHECK_EQ(error_at("2 $ 3"), 2L);
    CHECK_EQ(error_at("(1))"), 3L);
    CHECK_EQ(error_at("x y"), 2L);
    CHECK_EQ(error_at("1 + 2 ="), 6L);
    CHECK_EQ(error_at(" 1 + 2 \t"), -1L);
}

TEST(errors_point_at_the_first_wrong_character) {
    CHECK_EQ(error_at("1 + * 2"), 4L);
    CHECK_EQ(error_at("1 + "), 4L);
    CHECK_EQ(error_at(")"), 0L);
    CHECK_EQ(error_at("3 * (4 + )"), 9L);
    CHECK_EQ(error_at("2 ^"), 3L);
    CHECK_EQ(error_at("(a * (b + c)"), 12L);
}

TEST(text_keeps_groups_on_the_right) {
    for (const char* text : {"a - (b - c)", "a / (b / c)", "a - (b + c)", "a + (b + c)", "a * (b * c)", "a / (b * c)",
                             "a + (b - c) + d"}) {
        CHECK(reprinted(text) == text);
    }
    CHECK(reprinted("(a - b) - c") == "a - b - c");
    CHECK(reprinted("(a * b) / c") == "a * b / c");
}

TEST(text_has_no_spare_parentheses) {
    CHECK(reprinted("((a)) + (b * c)") == "a + b * c");
    CHECK(reprinted("(a^b)^c") == "(a^b)^c");
    CHECK(reprinted("a^(b^c)") == "a^b^c");
    CHECK(reprinted("(-a)^2") == "(-a)^2");
    CHECK(reprinted("-(a^2)") == "-a^2");
    CHECK(reprinted("-(a + b)") == "-(a + b)");
    CHECK(reprinted("-(a * b)") == "-(a * b)");
    CHECK(reprinted("(-a) * b") == "-a * b");
    CHECK(reprinted("a * (-b)") == "a * -b");
    CHECK(reprinted("a - (-b)") == "a - -b");
    CHECK(reprinted("2^(-x)") == "2^-x");
    CHECK(reprinted("-(-a)") == "--a");
    CHECK(reprinted("(a + b)^(c * d)") == "(a + b)^(c * d)");
    CHECK(reprinted("a^(-(b^c))") == "a^-b^c");
}

TEST(text_parses_back_into_the_same_tree) {
    std::vector<Ptr> trees;
    trees.push_back(bin('-', var("a"), bin('-', var("b"), bin('-', var("c"), var("d")))));
    trees.push_back(bin('^', bin('^', var("a"), var("b")), bin('^', var("c"), var("d"))));
    trees.push_back(bin('^', neg(var("a")), neg(bin('^', var("b"), neg(var("c"))))));
    trees.push_back(neg(bin('*', neg(bin('+', var("a"), num(1.5))), neg(neg(var("b"))))));
    trees.push_back(bin('/', bin('/', var("a"), var("b")), bin('/', var("c"), bin('*', var("d"), var("e")))));
    trees.push_back(bin('*', bin('+', num(1), num(2)), bin('^', bin('-', var("x"), num(3)), num(2))));
    trees.push_back(bin('+', num(100000), bin('*', num(0.125), num(12345678))));
    for (const Ptr& tree : trees) {
        const Ptr again = parse(to_text(*tree));
        CHECK(same(*again, *tree));
    }
}

TEST(dividing_by_zero_is_an_error) {
    CHECK(fails("1 / 0"));
    CHECK(fails("x / (y - y)", Env{{"x", 3}, {"y", 2}}));
    CHECK(fails("0 / 0"));
    CHECK_EQ(value_of("0 / 5"), 0.0);
    CHECK(fails("2 + 3 * (1 / (4 - 2 * 2))"));
}

TEST(powers_at_the_edges) {
    CHECK_EQ(value_of("0^0"), 1.0);
    CHECK_EQ(value_of("(-2)^3"), -8.0);
    CHECK_EQ(value_of("9^0.5"), 3.0);
    CHECK(fails("(-8)^0.5"));
    CHECK(fails("0^-1"));
    std::string message;
    try {
        value_of("a + unknown_rate", Env{{"a", 1}});
    } catch (const EvalError& error) {
        message = error.what();
    }
    CHECK(message.find("unknown_rate") != std::string::npos);
}

TEST(simplify_never_hides_an_error) {
    CHECK(simpler("x * 0") == "x * 0");
    CHECK(simpler("0 * y") == "0 * y");
    CHECK(simpler("0 * (1 / x)") == "0 * (1 / x)");
    CHECK(simpler("(a / b) * (3 - 3)") == "a / b * 0");
    CHECK_EQ(evaluate(*simplify(*parse("x * 0")), Env{{"x", 9}}), 0.0);
    bool threw = false;
    try {
        evaluate(*simplify(*parse("0 * unknown")));
    } catch (const EvalError&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(simplify_drops_only_the_listed_operands) {
    CHECK(simpler("x - 0") == "x");
    CHECK(simpler("x / 1") == "x");
    CHECK(simpler("x^1") == "x");
    CHECK(simpler("0 + x") == "x");
    CHECK(simpler("--x") == "x");
    CHECK(simpler("---x") == "-x");
    CHECK(simpler("(1 + 2) * (x + 0)") == "3 * x");
    CHECK(simpler("2 * (3 * x)") == "2 * (3 * x)");
    CHECK(simpler("0 - x") == "0 - x");
    CHECK(simpler("1 / x") == "1 / x");
    CHECK(simpler("x^0") == "x^0");
    CHECK(simpler("x - x") == "x - x");
}

TEST(constants_that_are_errors_stay) {
    CHECK(simpler("1 / 0 + x") == "1 / 0 + x");
    CHECK(simpler("(2 - 2)^(1 - 2) * 4") == "0^-1 * 4");
    CHECK(simpler("x - (0 - 3)") == "x - -3");
    CHECK(simpler("(0 - 2)^2") == "4");
    const Ptr folded = bin('^', num(-2), var("n"));
    CHECK(to_text(*folded) == "(-2)^n");
    CHECK_EQ(evaluate(*parse(to_text(*folded)), Env{{"n", 2}}), 4.0);
}

TEST(visitors_reach_every_node) {
    const Ptr tree = parse("-(a + 2) * b^-3 - 1");
    Census census;
    tree->accept(census);
    CHECK_EQ(census.numbers, 3);
    CHECK_EQ(census.names, 2);
    CHECK_EQ(census.minus, 2);
    CHECK_EQ(census.binary, 4);
    const Ptr copy = tree->clone();
    Binary* top = dynamic_cast<Binary*>(copy.get());
    CHECK(top != nullptr);
    top->right = num(7);
    CHECK(to_text(*tree) == "-(a + 2) * b^-3 - 1");
    CHECK(to_text(*copy) == "-(a + 2) * b^-3 - 7");
}

TEST_MAIN
