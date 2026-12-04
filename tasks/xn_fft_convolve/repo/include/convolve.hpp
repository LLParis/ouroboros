#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// Fast convolution and correlation of real sequences of arbitrary lengths
// (the lengths need not be powers of two and need not be equal). For inputs
// of magnitude about 1 and lengths up to 4096 every output must be within
// 1e-9 of the exact value. When either input is empty the result is empty.

// Linear convolution: na + nb - 1 values,
//   c[n] = sum over k of a[k] * b[n - k]       (terms with an index outside
//                                               its sequence are absent)
std::vector<double> convolve(const std::vector<double>& a, const std::vector<double>& b);

// Cross-correlation of a with b for every lag at which the sequences
// overlap. The lag L runs from -(nb - 1) to na - 1 and the value for lag L
// is stored at index L + (nb - 1), so the result has na + nb - 1 values:
//   r[L + nb - 1] = sum over n of a[n + L] * b[n]   (absent terms as above)
std::vector<double> correlate(const std::vector<double>& a, const std::vector<double>& b);

// Autocorrelation at the lags 0 .. n - 1 of a sequence of length n:
//   r[L] = sum over m from 0 to n - 1 - L of x[m + L] * x[m]
// The sequence does not wrap around: the sum has n - L terms.
std::vector<double> autocorrelate(const std::vector<double>& x);

// Linear convolution of integer sequences, exact: every output equals the
// integer value of the defining sum. Guaranteed for lengths up to 4096 and
// values of magnitude up to 1000.
std::vector<std::int64_t> convolve_exact(const std::vector<std::int64_t>& a, const std::vector<std::int64_t>& b);

