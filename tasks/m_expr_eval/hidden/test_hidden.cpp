#include <climits>
#include <random>
#include <string>

#include "expr.hpp"
#include "mini_test.hpp"

static int kind_of(const std::string& text) {
    try {
        evaluate(text);
    } catch (const EvalError& e) {
        return e.kind;
    }
    return -1;
}
static const int OVER = EvalError::Overflow;

TEST(mixed_chains_are_left_associative) {
    CHECK_EQ(evaluate("2 - 3 + 4"), 3LL);
    CHECK_EQ(evaluate("1-2-3-4"), -8LL);
    CHECK_EQ(evaluate("2 * 3 % 4"), 2LL);
    CHECK_EQ(evaluate("100 / 7 * 7"), 98LL);
    CHECK_EQ(evaluate("7 % 4 * 3"), 9LL);
    CHECK_EQ(evaluate("- 3 - -3"), 0LL);
    CHECK_EQ(evaluate("--3"), 3LL);
}

TEST(power_rules) {
    CHECK_EQ(evaluate("0^0"), 1LL);
    CHECK_EQ(evaluate("(-2)^3"), -8LL);
    CHECK_EQ(evaluate("-2^4"), -16LL);
    CHECK_EQ(evaluate("(2^3)^2"), 64LL);
    CHECK_EQ(evaluate("2^62"), 4611686018427387904LL);
    CHECK_EQ(kind_of("2^63"), OVER);
    CHECK_EQ(evaluate("(-2)^63"), LLONG_MIN);
    CHECK_EQ(evaluate("1^9223372036854775807"), 1LL);
    CHECK_EQ(evaluate("(-1)^9223372036854775807"), -1LL);
    CHECK_EQ(evaluate("2^-0"), 1LL);
    CHECK_EQ(evaluate("3 * 2 ^ 2"), 12LL);
}

TEST(overflow_and_the_smallest_value) {
    CHECK_EQ(kind_of("3037000500 * 3037000500"), OVER);
    CHECK_EQ(evaluate("3037000499 * 3037000499"), 9223372030926249001LL);
    CHECK_EQ(kind_of("4611686018427387904 * 2"), OVER);
    CHECK_EQ(evaluate("-4611686018427387904 * 2"), LLONG_MIN);
    CHECK_EQ(kind_of("(-9223372036854775807 - 1) * -1"), OVER);
    CHECK_EQ(evaluate("(-9223372036854775807 - 1) % -1"), 0LL);
    CHECK_EQ(evaluate("(-9223372036854775807 - 1) / 1"), LLONG_MIN);
    CHECK_EQ(kind_of("-1 * (-9223372036854775807 - 1) / -1"), OVER);
    CHECK_EQ(kind_of("(-9223372036854775807 - 1) / -1"), OVER);
    CHECK_EQ(evaluate("7 % -1"), 0LL);
    CHECK_EQ(kind_of("-(-9223372036854775807 - 1)"), OVER);
    CHECK_EQ(kind_of("9223372036854775808"), OVER);
    CHECK_EQ(kind_of("-9223372036854775807 - 2"), OVER);
}

TEST(division_rules) {
    CHECK_EQ(evaluate("-7 / 2"), -3LL);
    CHECK_EQ(evaluate("-7 % 2"), -1LL);
    CHECK_EQ(evaluate("7 % -2"), 1LL);
    CHECK_EQ(kind_of("5 % 0"), int(EvalError::DivideByZero));
    CHECK_EQ(kind_of("0 / (3 - 3)"), int(EvalError::DivideByZero));
}

TEST(syntax_errors) {
    for (const char* bad : {"", "   ", "1 2", "1)", "(1))", "2 * -", "* 3", "1 + (2", "--", "2 ^", "()", "1 + x", "3 $"})
        CHECK_EQ(kind_of(bad), int(EvalError::Syntax));
}

// Reference values come from the generator itself, which follows the grammar.
struct Gen {
    std::mt19937 rng;
    bool bad = false;
    std::string sp() { return rng() % 3 == 0 ? " " : ""; }
    static bool fits(__int128 v) { return v >= LLONG_MIN && v <= LLONG_MAX; }
    long long check(__int128 v) {
        if (!fits(v)) bad = true;
        return bad ? 0 : static_cast<long long>(v);
    }
    long long primary(std::string& out, int depth) {
        if (depth > 0 && rng() % 4 == 0) {
            out += "(" + sp();
            long long v = expr(out, depth - 1);
            out += sp() + ")";
            return v;
        }
        static const long long big[] = {3037000499LL, 4611686018427387904LL, 9223372036854775807LL, 65536LL};
        long long v = rng() % 8 == 0 ? big[rng() % 4] : static_cast<long long>(rng() % 21);
        out += std::to_string(v);
        return v;
    }
    long long unary(std::string& out, int depth) {
        if (rng() % 5 == 0) {
            out += "-" + sp();
            return check(-static_cast<__int128>(unary(out, depth)));
        }
        long long base = primary(out, depth);
        if (rng() % 5 != 0) return base;
        out += sp() + "^" + sp();
        long long e = unary(out, depth > 0 ? depth - 1 : 0);
        if (e < 0) bad = true;
        __int128 r = 1;
        for (long long i = 0; !bad && i < e && r != 0; ++i) {
            if (base == 1 || (base == -1 && i > 0)) { r = base == 1 ? 1 : (e % 2 ? -1 : 1); break; }
            r = check(r * base);
        }
        return bad ? 0 : static_cast<long long>(r);
    }
    long long term(std::string& out, int depth) {
        long long v = unary(out, depth);
        for (int n = rng() % 3; n > 0; --n) {
            int op = rng() % 3;
            out += sp() + "*/%"[op] + sp();
            long long w = unary(out, depth);
            if (bad) continue;
            if (op == 0) v = check(static_cast<__int128>(v) * w);
            else if (w == 0) bad = true;
            else if (op == 1) v = check(static_cast<__int128>(v) / w);
            else v = check(static_cast<__int128>(v) % w);
        }
        return v;
    }
    long long expr(std::string& out, int depth) {
        long long v = term(out, depth);
        for (int n = rng() % 4; n > 0; --n) {
            bool plus = rng() % 2;
            out += sp() + (plus ? "+" : "-") + sp();
            long long w = term(out, depth);
            if (!bad) v = check(plus ? static_cast<__int128>(v) + w : static_cast<__int128>(v) - w);
        }
        return v;
    }
};

TEST(random_expressions_match_the_grammar) {
    Gen g{std::mt19937(2024)};
    int errors = 0;
    for (int i = 0; i < 30000; ++i) {
        g.bad = false;
        std::string text;
        long long want = g.expr(text, 3);
        if (g.bad) {
            ++errors;
            CHECK(kind_of(text) >= 0);
        } else {
            CHECK_EQ(evaluate(text), want);
        }
    }
    CHECK(errors > 100 && errors < 25000);
}

TEST_MAIN
