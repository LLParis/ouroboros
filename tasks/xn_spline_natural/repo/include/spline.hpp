#pragma once
#include <vector>

// The natural cubic spline S through the points (x[i], y[i]), i = 0..n-1,
// n >= 2, with x strictly increasing. S is the unique function such that
//
//   - S(x[i]) = y[i] for every i,
//   - on each segment [x[i], x[i + 1]] S is a polynomial of degree <= 3,
//   - S, S' and S'' are continuous on [x[0], x[n - 1]],
//   - S''(x[0]) = S''(x[n - 1]) = 0   (the "natural" end conditions).
//
// The knots may be spaced unevenly. With n == 2 the spline is the straight
// line through the two points.
//
// Outside [x[0], x[n - 1]] S is continued by straight lines: to the left of
// x[0] it is the line through (x[0], y[0]) with slope S'(x[0]), to the right
// of x[n - 1] the line through (x[n - 1], y[n - 1]) with slope S'(x[n - 1]).
struct Spline {
    std::vector<double> x;  // knots
    std::vector<double> y;  // values at the knots
    std::vector<double> m;  // m[i] = S''(x[i]); m.front() == m.back() == 0
};

// Builds the spline. For data of magnitude about 1 every m[i], and every
// result of the three functions below, must be within 1e-10 of the exact
// mathematical value.
//
// Throws std::invalid_argument if there are fewer than 2 points, if x and y
// differ in length, if any x[i] or y[i] is not finite, or unless
// x[0] < x[1] < ... < x[n - 1] (equal neighbours are rejected as well).
Spline make_spline(const std::vector<double>& x, const std::vector<double>& y);

// The clamped (complete) cubic spline: defined exactly like the natural
// spline above, except that the two natural end conditions are replaced by
// prescribed end slopes,
//   S'(x[0]) = slope_first   and   S'(x[n - 1]) = slope_last.
// Its m.front() and m.back() are in general not zero. Everything else,
// including the straight continuation outside the knots, the accuracy
// requirement and the rejected inputs, is as for make_spline; the slopes
// must be finite as well. A consequence worth knowing: for data taken from a
// cubic polynomial p, with the end slopes of p, the clamped spline is p.
Spline make_clamped_spline(const std::vector<double>& x, const std::vector<double>& y, double slope_first,
                           double slope_last);

// S(t) for any finite t, inside or outside the knot range.
double spline_value(const Spline& s, double t);

// S'(t) for any finite t. Outside the knot range this is the slope of the
// straight continuation.
double spline_slope(const Spline& s, double t);

// The definite integral of S from a to b, for any finite a and b: the limits
// may lie anywhere, inside a segment or outside the knot range (where the
// straight continuation is integrated), and a > b gives the negative of the
// integral from b to a.
double spline_integral(const Spline& s, double a, double b);

// `count` values of S at evenly spaced arguments from t0 to t1, both ends
// included: sample j is taken at t0 + j * (t1 - t0) / (count - 1), and the
// last sample is S(t1) exactly. count == 1 gives {S(t0)}, count == 0 an
// empty result. t1 < t0 is allowed (the samples then run backwards).
std::vector<double> spline_resample(const Spline& s, double t0, double t1, std::size_t count);

