#pragma once
#include <cstddef>
#include <vector>

// Conventions shared by the whole library
// ---------------------------------------
// * Probabilities are stored as natural logarithms. Probability 0 is stored
//   as -infinity and is a legal value everywhere: models may forbid
//   transitions, start states and emissions.
// * No function may return NaN for legal input, and results must stay
//   accurate when the probabilities involved are far too small (or the
//   logarithms far too large) for exp() to represent.
// * Invalid arguments throw std::invalid_argument unless a comment names
//   another exception.

// log(sum of exp(v[i])) over the n values at v. The mathematical value, for
// any mix of finite values and -infinity: -infinity when n is 0 or every
// term is -infinity.
double log_sum_exp(const double* v, std::size_t n);

inline double log_sum_exp(const std::vector<double>& v) { return log_sum_exp(v.data(), v.size()); }
