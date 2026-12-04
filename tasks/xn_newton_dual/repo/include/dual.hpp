#pragma once
#include <cstddef>
#include <vector>

// Forward-mode automatic differentiation.
//
// A Dual carries the value of an expression together with its gradient with
// respect to a fixed list of independent variables: grad[i] is the partial
// derivative of the expression with respect to variable i.
//
// Conventions that every operation below must honor:
//
//   (1) An empty gradient means "constant": the same as all zeros, for any
//       number of variables. A plain double converts to such a constant.
//   (2) When two operands both have a non-empty gradient the sizes must be
//       equal; otherwise the operation throws std::invalid_argument. The
//       result's gradient has that size, and it is empty only if both
//       operands were constants.
//   (3) `val` of a result is the value of the mathematical function at the
//       operand values, and `grad` is its exact gradient by the chain rule.
//   (4) A gradient entry that is exactly 0 in an operand means that the
//       operand does not depend on that variable, so it contributes exactly
//       0 to the same entry of the result. That holds even at points where
//       the function's own derivative is infinite: sqrt at 0 applied to an
//       expression with gradient (0, 1) has gradient (0, +infinity), not
//       (NaN, +infinity).
//   (5) Outside the real domain of a function the value is whatever <cmath>
//       returns for it, unless a function below says otherwise.
struct Dual {
    double val = 0.0;
    std::vector<double> grad;

    Dual() = default;
    Dual(double value) : val(value) {}  // a constant
};

// Independent variable number `index` out of `count`, with the given value:
// its gradient is the unit vector e_index of length count.
// Throws std::invalid_argument unless index < count.
Dual variable(double value, std::size_t index, std::size_t count);

Dual operator+(const Dual& a, const Dual& b);
Dual operator-(const Dual& a, const Dual& b);
Dual operator*(const Dual& a, const Dual& b);
Dual operator/(const Dual& a, const Dual& b);
Dual operator-(const Dual& a);

Dual sqrt(const Dual& a);
Dual exp(const Dual& a);
Dual log(const Dual& a);
Dual sin(const Dual& a);
Dual cos(const Dual& a);

// a raised to the constant real power p. Besides a.val > 0 this must work
//   - for a.val < 0 when p is an integer, and
//   - for a.val == 0 when p >= 1, where the derivative is the limit of the
//     derivative from the right (1 for p == 1, 0 for p > 1).
Dual pow(const Dual& a, double p);

// The Euclidean length sqrt(a^2 + b^2) and its gradient. Both must be
// accurate to a relative error of 1e-12 whenever the true results are
// representable, also when a.val^2 or b.val^2 would overflow or underflow
// (operands near 1e200 or 1e-200). At a.val == b.val == 0, where the function
// has no derivative, the gradient is defined to be all zeros (non-empty if
// an operand's gradient is non-empty).
Dual hypot(const Dual& a, const Dual& b);

// The angle of the point (x, y), i.e. std::atan2(y.val, x.val), in
// (-pi, pi], and its gradient with respect to the variables.
// Throws std::domain_error at x.val == y.val == 0.
Dual atan2(const Dual& y, const Dual& x);

