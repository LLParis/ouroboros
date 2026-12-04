#pragma once
#include <cstddef>
#include <vector>

#include "fft.hpp"

// All three functions work on real sequences whose length N is a power of
// two and throw std::invalid_argument for any other length (0 included).

// The first N / 2 + 1 bins X[0] .. X[N / 2] of the forward transform of x
// (see fft.hpp). For real input the remaining bins carry no further
// information.
std::vector<Complex> rfft(const std::vector<double>& x);

// The inverse of rfft: the real sequence x of length n with rfft(x) == X.
// X must have n / 2 + 1 entries, otherwise std::invalid_argument is thrown.
// The imaginary parts of X[0] and of X[n / 2], which are zero for the
// transform of any real sequence, are ignored.
std::vector<double> irfft(const std::vector<Complex>& X, std::size_t n);

// One-sided power spectrum P[0] .. P[N / 2]. Let X be the full two-sided
// forward transform of x, with bins 0 .. N - 1. Bin j and bin N - j describe
// the same frequency. P[k] is the sum of |X[j]|^2 / N^2 over all DISTINCT
// two-sided bins j that describe frequency k, that is over j = k and
// j = N - k. Consequently the P[k] add up to the mean of x[n]^2 for every
// signal.
std::vector<double> power_spectrum(const std::vector<double>& x);

