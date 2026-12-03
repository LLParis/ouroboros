#pragma once
#include <complex>
#include <cstddef>
#include <vector>

using cd = std::complex<double>;

// In-place radix-2 transform. The length must be a power of two, at least 1;
// anything else throws std::invalid_argument.
//   forward: X[k] = sum over j of x[j] exp(-2 pi i j k / n)
//   inverse: x[j] = (1 / n) sum over k of X[k] exp(+2 pi i j k / n)
void fft(std::vector<cd>& a, bool inverse);

// Forward transform of a real signal, computed with a complex transform of half
// the length. The length n must be a power of two, at least 2, or it throws
// std::invalid_argument. Returns entries X[0] through X[n / 2].
std::vector<cd> rfft(const std::vector<double>& x);

// Inverse of rfft, again using a complex transform of half the length. Throws
// std::invalid_argument unless n is a power of two, at least 2, and spectrum has
// n / 2 + 1 entries.
std::vector<double> irfft(const std::vector<cd>& spectrum, std::size_t n);

// Linear convolution, with a.size() + b.size() - 1 entries, for inputs of any
// lengths in either order. Returns an empty vector if either input is empty.
std::vector<double> convolve(const std::vector<double>& a, const std::vector<double>& b);
