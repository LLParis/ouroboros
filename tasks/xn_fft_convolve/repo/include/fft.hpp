#pragma once
#include <complex>
#include <cstddef>
#include <vector>

using Complex = std::complex<double>;

// The smallest power of two that is >= n; next_pow2(0) == 1 and a power of
// two is returned unchanged. Throws std::length_error if that power does not
// fit in std::size_t.
std::size_t next_pow2(std::size_t n);

// In-place discrete Fourier transform of a sequence whose length N is a
// power of two (N == 1 is a power of two; its transform is the sequence
// itself).
//
//   forward (inverse == false):   X[k] = sum over n of x[n] * exp(-2 pi i k n / N)
//   inverse (inverse == true):    x[n] = (1 / N) * sum over k of X[k] * exp(+2 pi i k n / N)
//
// so that the inverse of the forward transform is the original sequence.
// For values of magnitude about 1 every output must be within N * 1e-13 of
// the exact sum.
//
// Throws std::invalid_argument if the length is 0 or not a power of two.
void fft(std::vector<Complex>& a, bool inverse);

