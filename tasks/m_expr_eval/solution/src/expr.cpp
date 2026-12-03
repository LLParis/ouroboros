#include "expr.hpp"

#include <cctype>
#include <climits>

namespace {

[[noreturn]] void fail(EvalError::Kind kind, const char* what) { throw EvalError(kind, what); }

long long add(long long a, long long b) {
    long long r;
    if (__builtin_add_overflow(a, b, &r)) fail(EvalError::Overflow, "overflow");
    return r;
}
long long sub(long long a, long long b) {
    long long r;
    if (__builtin_sub_overflow(a, b, &r)) fail(EvalError::Overflow, "overflow");
    return r;
}
long long mul(long long a, long long b) {
    long long r;
    if (__builtin_mul_overflow(a, b, &r)) fail(EvalError::Overflow, "overflow");
    return r;
}
long long div(long long a, long long b) {
    if (b == 0) fail(EvalError::DivideByZero, "division by zero");
    if (a == LLONG_MIN && b == -1) fail(EvalError::Overflow, "overflow");
    return a / b;
}
long long mod(long long a, long long b) {
    if (b == 0) fail(EvalError::DivideByZero, "division by zero");
    if (b == -1) return 0;
    return a % b;
}
long long power(long long base, long long exp) {
    if (exp < 0) fail(EvalError::NegativeExponent, "negative exponent");
    long long result = 1;
    while (exp > 0) {
        if (exp & 1) result = mul(result, base);
        exp >>= 1;
        if (exp > 0) base = mul(base, base);
    }
    return result;
}

class Parser {
public:
    explicit Parser(std::string_view s) : s_(s) {}

    long long run() {
        long long v = expr();
        skip();
        if (pos_ != s_.size()) fail(EvalError::Syntax, "unexpected text");
        return v;
    }

private:
    void skip() {
        while (pos_ < s_.size() && s_[pos_] == ' ') ++pos_;
    }
    bool eat(char c) {
        skip();
        if (pos_ < s_.size() && s_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    long long expr() {
        long long v = term();
        while (true) {
            if (eat('+')) v = add(v, term());
            else if (eat('-')) v = sub(v, term());
            else return v;
        }
    }

    long long term() {
        long long v = unary();
        while (true) {
            if (eat('*')) v = mul(v, unary());
            else if (eat('/')) v = div(v, unary());
            else if (eat('%')) v = mod(v, unary());
            else return v;
        }
    }

    long long unary() {
        if (eat('-')) return sub(0, unary());
        return pow_expr();
    }

    long long pow_expr() {
        long long base = primary();
        if (eat('^')) return power(base, unary());
        return base;
    }

    long long primary() {
        if (eat('(')) {
            long long v = expr();
            if (!eat(')')) fail(EvalError::Syntax, "missing )");
            return v;
        }
        skip();
        if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            fail(EvalError::Syntax, "expected a number");
        }
        long long v = 0;
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            v = add(mul(v, 10), s_[pos_++] - '0');
        }
        return v;
    }

    std::string_view s_;
    std::size_t pos_ = 0;
};

}  // namespace

long long evaluate(std::string_view text) { return Parser(text).run(); }

