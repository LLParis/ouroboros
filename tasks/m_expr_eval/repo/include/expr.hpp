#pragma once
#include <stdexcept>
#include <string_view>

// Integer expression evaluator over long long.
//
//   expr    := term (('+' | '-') term)*            left associative
//   term    := unary (('*' | '/' | '%') unary)*     left associative
//   unary   := '-' unary | power
//   power   := primary ('^' unary)?                 so 2^3^2 is 2^9, -2^2 is -4, 2^-1 is legal syntax
//   primary := digits | '(' expr ')'
//
// Spaces may appear between tokens. Anything else, including text left over
// after a complete expression, is a Syntax error.
//
// '/' truncates toward zero and '%' takes the sign of the dividend, as in C++.
// x^0 is 1 for every x, including 0. x^y must stay fast for any y: its time grows
// with the number of bits in y, not with y. A negative exponent is a NegativeExponent
// error. Division or remainder by zero is DivideByZero. Every literal and every
// intermediate result must fit in long long; if the exact mathematical value does
// not, the error is Overflow. If it does fit, that value is the answer.
struct EvalError : std::runtime_error {
    enum Kind { Syntax, DivideByZero, Overflow, NegativeExponent };
    EvalError(Kind k, const char* what) : std::runtime_error(what), kind(k) {}
    Kind kind;
};

long long evaluate(std::string_view text);

