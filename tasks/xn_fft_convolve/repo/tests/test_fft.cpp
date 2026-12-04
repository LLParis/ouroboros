#include <cmath>
#include <stdexcept>

#include "convolve.hpp"
#include "fft.hpp"
#include "mini_test.hpp"
#include "realfft.hpp"
#include "spectral.hpp"

static void expect_complex(Complex got, Complex want, double eps) {
    CHECK_NEAR(got.real(), want.real(), eps);
    CHECK_NEAR(got.imag(), want.imag(), eps);
}

TEST(bin_layout_for_even_lengths) {
    std::vector<Complex> a{1.0, 0.0, 0.0, 0.0};
    fft(a, false);
    for (const Complex& v : a) expect_complex(v, Complex(1.0, 0.0), 1e-12);
    const std::vector<double> f = fft_frequencies(8, 8.0);
    const double want[8] = {0.0, 1.0, 2.0, 3.0, -4.0, -3.0, -2.0, -1.0};
    for (std::size_t k = 0; k < 8; ++k) CHECK_NEAR(f[k], want[k], 1e-12);
    const std::vector<double> shifted = fftshift(f);
    for (std::size_t k = 0; k < 8; ++k) CHECK_NEAR(shifted[k], double(k) - 4.0, 1e-12);
    const std::vector<double> back = ifftshift(shifted);
    for (std::size_t k = 0; k < 8; ++k) CHECK_NEAR(back[k], want[k], 1e-12);
    const std::vector<double> half = rfft_frequencies(8, 16.0);
    CHECK_EQ(half.size(), std::size_t(5));
    CHECK_NEAR(half[4], 8.0, 1e-12);
    const std::vector<double> w = hann_window(4, false);
    CHECK_NEAR(w[0], 0.0, 1e-12);
    CHECK_NEAR(w[1], 0.75, 1e-12);
    CHECK_NEAR(w[2], 0.75, 1e-12);
    CHECK_NEAR(w[3], 0.0, 1e-12);
}

TEST(spectrum_of_a_delayed_impulse) {
    std::vector<Complex> a{0.0, 1.0, 0.0, 0.0};
    fft(a, false);
    expect_complex(a[0], Complex(1.0, 0.0), 1e-12);
    expect_complex(a[1], Complex(0.0, -1.0), 1e-12);
    expect_complex(a[2], Complex(-1.0, 0.0), 1e-12);
    expect_complex(a[3], Complex(0.0, 1.0), 1e-12);
}

TEST(forward_then_inverse_is_identity) {
    const std::vector<Complex> x{{1.0, 0.5}, {-2.0, 1.0}, {0.25, -3.0}, {4.0, 0.0},
                                 {0.0, 0.0}, {1.5, 1.5},  {-1.0, 2.0},  {3.0, -0.5}};
    std::vector<Complex> a = x;
    fft(a, false);
    fft(a, true);
    for (std::size_t i = 0; i < x.size(); ++i) expect_complex(a[i], x[i], 1e-12);
}

TEST(real_transform_of_a_ramp) {
    const std::vector<Complex> X = rfft({1.0, 2.0, 3.0, 4.0});
    CHECK_EQ(X.size(), std::size_t(3));
    expect_complex(X[0], Complex(10.0, 0.0), 1e-12);
    expect_complex(X[1], Complex(-2.0, 2.0), 1e-12);
    expect_complex(X[2], Complex(-2.0, 0.0), 1e-12);
}

TEST(power_spectrum_of_a_pure_tone) {
    const double pi = std::acos(-1.0);
    std::vector<double> x(8);
    for (std::size_t n = 0; n < 8; ++n) x[n] = std::cos(2.0 * pi * double(n) / 8.0);
    const std::vector<double> P = power_spectrum(x);
    CHECK_EQ(P.size(), std::size_t(5));
    for (std::size_t k = 0; k < 5; ++k) CHECK_NEAR(P[k], k == 1 ? 0.5 : 0.0, 1e-12);
}

TEST(convolution_of_short_sequences) {
    const std::vector<double> c = convolve({1.0, 2.0, 3.0}, {1.0, 0.0, 2.0});
    CHECK_EQ(c.size(), std::size_t(5));
    const double want[5] = {1.0, 2.0, 5.0, 4.0, 6.0};
    for (std::size_t i = 0; i < 5; ++i) CHECK_NEAR(c[i], want[i], 1e-9);
}

TEST(convolution_with_a_delayed_impulse_shifts) {
    const std::vector<double> c = convolve({0.0, 0.0, 1.0}, {4.0, 5.0, 6.0, 7.0});
    CHECK_EQ(c.size(), std::size_t(6));
    const double want[6] = {0.0, 0.0, 4.0, 5.0, 6.0, 7.0};
    for (std::size_t i = 0; i < 6; ++i) CHECK_NEAR(c[i], want[i], 1e-9);
}

TEST(autocorrelation_of_an_impulse) {
    const std::vector<double> r = autocorrelate({3.0, 0.0, 0.0, 0.0});
    CHECK_EQ(r.size(), std::size_t(4));
    CHECK_NEAR(r[0], 9.0, 1e-9);
    for (std::size_t lag = 1; lag < 4; ++lag) CHECK_NEAR(r[lag], 0.0, 1e-9);
}

TEST(sizes_and_bad_lengths) {
    CHECK_EQ(next_pow2(5), std::size_t(8));
    CHECK_EQ(next_pow2(8), std::size_t(8));
    CHECK_EQ(next_pow2(9), std::size_t(16));
    int n = 0;
    try {
        std::vector<Complex> a(6);
        fft(a, false);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        rfft({1.0, 2.0, 3.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 2);
}

TEST_MAIN

