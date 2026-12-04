#pragma once
#include <cstddef>
#include <vector>

// Helpers for laying out and windowing spectra. n is any length here, not
// only a power of two; odd lengths are as valid as even ones.

// The frequency that each bin of a two-sided transform of length n stands
// for, when the signal was sampled at `sample_rate`: bin k is the frequency
// k * sample_rate / n, reported in the range [-sample_rate / 2,
// sample_rate / 2). So the first bins are non-negative, the later ones are
// the negative frequencies (bin n - 1 is -sample_rate / n), and for even n
// the middle bin n / 2 is reported as -sample_rate / 2. n == 0 gives an
// empty result.
std::vector<double> fft_frequencies(std::size_t n, double sample_rate);

// The frequencies of the n / 2 + 1 bins that rfft returns: k * sample_rate /
// n for k = 0 .. n / 2, all non-negative. Throws std::invalid_argument for
// n == 0.
std::vector<double> rfft_frequencies(std::size_t n, double sample_rate);

// Reorders the bins of a two-sided spectrum so that their frequencies, as
// given by fft_frequencies, are in increasing order (the zero frequency ends
// up in the middle). Works for every length.
std::vector<double> fftshift(const std::vector<double>& bins);

// The exact inverse of fftshift for every length:
// ifftshift(fftshift(v)) == v and fftshift(ifftshift(v)) == v.
std::vector<double> ifftshift(const std::vector<double>& bins);

// The Hann window of length n: w[i] = 0.5 - 0.5 * cos(2 pi i / D), where
// D = n for a periodic window (used for spectral analysis) and D = n - 1 for
// a symmetric window (whose first and last values are 0). A window of
// length 1 is {1} in both cases and a window of length 0 is empty.
std::vector<double> hann_window(std::size_t n, bool periodic);

