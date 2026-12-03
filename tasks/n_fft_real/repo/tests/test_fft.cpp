#include <numbers>

#include "fft.hpp"
#include "mini_test.hpp"

static cd dft_entry(const std::vector<cd>& x, std::size_t k) {
    cd sum = 0.0;
    for (std::size_t j = 0; j < x.size(); ++j) {
        sum += x[j] * std::polar(1.0, -2.0 * std::numbers::pi * double(j * k) / double(x.size()));
    }
    return sum;
}

TEST(forward_of_complex_signal) {
    std::vector<cd> x{{1, 2}, {-1, 0.5}, {3, -1}, {0, 4}, {2, 2}, {-3, 1}, {0.5, 0}, {1, -2}};
    std::vector<cd> a = x;
    fft(a, false);
    for (std::size_t k = 0; k < 8; ++k) {
        cd expect = dft_entry(x, k);
        CHECK_NEAR(a[k].real(), expect.real(), 1e-10);
        CHECK_NEAR(a[k].imag(), expect.imag(), 1e-10);
    }
}

TEST(complex_round_trip) {
    std::vector<cd> x{{1, 2}, {-1, 0.5}, {3, -1}, {0, 4}};
    std::vector<cd> a = x;
    fft(a, false);
    fft(a, true);
    for (std::size_t k = 0; k < 4; ++k) {
        CHECK_NEAR(a[k].real(), x[k].real(), 1e-12);
        CHECK_NEAR(a[k].imag(), x[k].imag(), 1e-12);
    }
}

TEST(real_transform_matches_dft) {
    std::vector<double> x{1, 3, -2, 0.5, 4, -1, 0, 2, 7, -3, 1, 1, 0.25, -5, 2, 6};
    std::vector<cd> xc(x.begin(), x.end());
    std::vector<cd> spectrum = rfft(x);
    CHECK_EQ(spectrum.size(), std::size_t(9));
    for (std::size_t k = 0; k <= 8; ++k) {
        cd expect = dft_entry(xc, k);
        CHECK_NEAR(spectrum[k].real(), expect.real(), 1e-10);
        CHECK_NEAR(spectrum[k].imag(), expect.imag(), 1e-10);
    }
}

TEST(real_round_trip) {
    std::vector<double> x{1, 3, -2, 0.5, 4, -1, 0, 2};
    std::vector<double> back = irfft(rfft(x), 8);
    for (std::size_t j = 0; j < 8; ++j) CHECK_NEAR(back[j], x[j], 1e-11);
}

TEST(convolve_small) {
    std::vector<double> c = convolve({1, 2, 3}, {4, 5});
    CHECK_EQ(c.size(), std::size_t(4));
    CHECK_NEAR(c[0], 4.0, 1e-10);
    CHECK_NEAR(c[1], 13.0, 1e-10);
    CHECK_NEAR(c[2], 22.0, 1e-10);
    CHECK_NEAR(c[3], 15.0, 1e-10);
}

TEST_MAIN
