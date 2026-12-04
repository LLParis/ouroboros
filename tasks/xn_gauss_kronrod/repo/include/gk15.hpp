#pragma once
#include <functional>

struct RuleResult {
    double value = 0.0;  // 15-point Kronrod estimate
    double gauss = 0.0;  // embedded 7-point Gauss estimate
    double error = 0.0;  // |value - gauss|
};

// The 15-point Gauss-Kronrod rule for the integral of f from a to b, where a
// and b are finite and b < a is allowed (the result then has the opposite
// sign of the integral from b to a).
//
//   - value is exact up to rounding for every polynomial of degree <= 22;
//   - gauss is the result of the 7-point Gauss rule, whose nodes are 7 of the
//     same 15 points; it is exact up to rounding for every polynomial of
//     degree <= 13 and is not exact for degree 14;
//   - error == |value - gauss| exactly;
//   - f is called exactly 15 times, only at points strictly between a and b;
//     when a == b it is not called at all and all three fields are 0.
//
// Throws std::invalid_argument if a or b is not finite.
RuleResult gk15(const std::function<double(double)>& f, double a, double b);

