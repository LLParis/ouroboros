#pragma once
#include <map>
#include <stdexcept>
#include <string>

#include "expr.hpp"

// ---------------------------------------------------------------------------
// Printing
//
//   T1  + - * / are written with one space on each side, ^ and unary minus
//       with none: "a + b * c", "a^b", "-a".
//   T2  A number is written the way printf("%.10g") writes it: 2, 0.5, 1e+20.
//       A negative number counts as unary minus applied to its magnitude,
//       for the text and for rule T3.
//   T3  Parentheses are written exactly where the text would otherwise parse
//       (include/parse.hpp) into a different tree, and nowhere else.
//   T4  So for every tree without negative numbers, parsing to_text(tree)
//       gives a tree that is the same as the original.
// ---------------------------------------------------------------------------
std::string to_text(const Node& node);

// ---------------------------------------------------------------------------
// Evaluation
//
//   E1  A name takes its value from the environment. A name that is not in
//       it is an EvalError whose what() contains the name.
//   E2  Dividing by zero is an EvalError. It never yields an infinity or a
//       not-a-number.
//   E3  x^y is the real power. 0^0 is 1. A power without a finite real
//       value, such as (-8)^0.5 or 0^-1, is an EvalError.
//   E4  Operands are evaluated left before right, and the first error ends
//       the evaluation.
// ---------------------------------------------------------------------------
using Env = std::map<std::string, double>;

class EvalError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

double evaluate(const Node& node, const Env& env = {});

// ---------------------------------------------------------------------------
// Simplification
//
//   S1  simplify returns a new tree and leaves its argument untouched. For
//       every environment, the result evaluates to the value the argument
//       evaluates to, and it is an error to evaluate exactly when the
//       argument is an error to evaluate.
//   S2  Within S1, a subtree without names that has a value is replaced by
//       that number; one that is an error stays as it is.
//   S3  Within S1, these operands disappear: an added or subtracted 0
//       ("x + 0", "0 + x", "x - 0"), a factor or divisor 1 ("x * 1",
//       "1 * x", "x / 1"), an exponent 1 ("x^1"), and a doubled unary minus
//       ("--x"). No other rewriting is done.
// ---------------------------------------------------------------------------
Ptr simplify(const Node& node);
