#include <cmath>
#include <cstdint>
#include <stdexcept>

#include "convolve.hpp"
#include "fft.hpp"
#include "mini_test.hpp"
#include "realfft.hpp"
#include "spectral.hpp"

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

struct Lcg {
    std::uint64_t s;
    explicit Lcg(std::uint64_t seed) : s(seed * 2654435761ULL + 99) {}
    std::uint64_t next() {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        return s >> 33;
    }
    double unit() { return double(next() % 2000) / 1000.0 - 1.0; }  // [-1, 1)
};

static std::vector<double> reals(std::size_t n, std::uint64_t seed) {
    Lcg g(seed);
    std::vector<double> v(n);
    for (double& x : v) x = g.unit();
    return v;
}

// The defining sum, in extended precision.
static std::vector<Complex> slow_dft(const std::vector<Complex>& x, bool inverse) {
    const std::size_t n = x.size();
    const long double pi = std::acos(-1.0L);
    std::vector<Complex> out(n);
    for (std::size_t k = 0; k < n; ++k) {
        long double re = 0.0L, im = 0.0L;
        for (std::size_t j = 0; j < n; ++j) {
            const long double angle = (inverse ? 2.0L : -2.0L) * pi * static_cast<long double>((k * j) % n) / n;
            const long double c = std::cos(angle), s = std::sin(angle);
            re += x[j].real() * c - x[j].imag() * s;
            im += x[j].real() * s + x[j].imag() * c;
        }
        if (inverse) {
            re /= n;
            im /= n;
        }
        out[k] = Complex(static_cast<double>(re), static_cast<double>(im));
    }
    return out;
}

static std::vector<double> slow_convolve(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.empty() || b.empty()) return {};
    std::vector<long double> acc(a.size() + b.size() - 1, 0.0L);
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t j = 0; j < b.size(); ++j) acc[i + j] += static_cast<long double>(a[i]) * b[j];
    return std::vector<double>(acc.begin(), acc.end());
}

TEST(transform_of_length_one_and_two) {
    std::vector<Complex> one{Complex(2.5, -1.0)};
    fft(one, false);
    CHECK_EQ(one[0].real(), 2.5);
    CHECK_EQ(one[0].imag(), -1.0);
    fft(one, true);
    CHECK_EQ(one[0].real(), 2.5);
    std::vector<Complex> two{Complex(3.0, 1.0), Complex(1.0, -1.0)};
    fft(two, false);
    CHECK_NEAR(two[0].real(), 4.0, 1e-12);
    CHECK_NEAR(two[0].imag(), 0.0, 1e-12);
    CHECK_NEAR(two[1].real(), 2.0, 1e-12);
    CHECK_NEAR(two[1].imag(), 2.0, 1e-12);
    const std::vector<Complex> X = rfft({7.0});
    CHECK_EQ(X.size(), std::size_t(1));
    CHECK_NEAR(X[0].real(), 7.0, 1e-12);
    CHECK_NEAR(irfft({Complex(7.0, 0.0)}, 1)[0], 7.0, 1e-12);
    CHECK_NEAR(power_spectrum({-3.0})[0], 9.0, 1e-12);
}

TEST(transform_matches_the_defining_sum) {
    for (std::size_t n : {2u, 4u, 8u, 16u, 64u, 256u}) {
        Lcg g(n);
        std::vector<Complex> x(n);
        for (Complex& v : x) v = Complex(g.unit(), g.unit());
        for (bool inverse : {false, true}) {
            std::vector<Complex> fast = x;
            fft(fast, inverse);
            const std::vector<Complex> slow = slow_dft(x, inverse);
            for (std::size_t k = 0; k < n; ++k) {
                CHECK_NEAR(fast[k].real(), slow[k].real(), 1e-13 * double(n));
                CHECK_NEAR(fast[k].imag(), slow[k].imag(), 1e-13 * double(n));
            }
        }
    }
}

TEST(large_round_trip_and_energy) {
    const std::size_t n = 4096;
    Lcg g(7);
    std::vector<Complex> x(n);
    double energy = 0.0;
    for (Complex& v : x) {
        v = Complex(g.unit(), g.unit());
        energy += std::norm(v);
    }
    std::vector<Complex> a = x;
    fft(a, false);
    double spectral = 0.0;
    for (const Complex& v : a) spectral += std::norm(v);
    CHECK_NEAR(spectral / double(n), energy, 1e-8);
    fft(a, true);
    for (std::size_t i = 0; i < n; ++i) {
        CHECK_NEAR(a[i].real(), x[i].real(), 1e-11);
        CHECK_NEAR(a[i].imag(), x[i].imag(), 1e-11);
    }
}

TEST(inverse_real_transform_round_trip) {
    for (std::size_t n : {2u, 4u, 8u, 64u, 1024u}) {
        const std::vector<double> x = reals(n, 100 + n);
        const std::vector<Complex> X = rfft(x);
        CHECK_EQ(X.size(), n / 2 + 1);
        const std::vector<double> back = irfft(X, n);
        CHECK_EQ(back.size(), n);
        for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(back[i], x[i], 1e-11);
    }
}

TEST(inverse_real_transform_of_known_bins) {
    const double pi = std::acos(-1.0);
    // A sine at frequency 1 over 8 samples has X[1] = -4i and nothing else.
    std::vector<Complex> X(5);
    X[1] = Complex(0.0, -4.0);
    std::vector<double> x = irfft(X, 8);
    for (std::size_t n = 0; n < 8; ++n) CHECK_NEAR(x[n], std::sin(2.0 * pi * double(n) / 8.0), 1e-12);
    // Imaginary parts of the first and last bin are ignored.
    std::vector<Complex> Y(3);
    Y[0] = Complex(4.0, 5.0);
    Y[1] = Complex(0.0, 2.0);
    Y[2] = Complex(-4.0, 9.0);
    const std::vector<double> y = irfft(Y, 4);
    const double want[4] = {0.0, 1.0, 0.0, 3.0};
    for (std::size_t n = 0; n < 4; ++n) CHECK_NEAR(y[n], want[n], 1e-12);
    int bad = 0;
    bad += throws<std::invalid_argument>([&] { irfft(Y, 8); });
    bad += throws<std::invalid_argument>([&] { irfft(Y, 6); });
    bad += throws<std::invalid_argument>([&] { irfft({}, 0); });
    CHECK_EQ(bad, 3);
}

TEST(power_spectrum_adds_up_to_the_mean_square) {
    for (std::size_t n : {2u, 4u, 16u, 256u}) {
        std::vector<double> x = reals(n, 300 + n);
        double mean = 0.0, alternating = 0.0, mean_square = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            x[i] += 0.75;  // a clear constant part
            mean += x[i];
            alternating += (i % 2 == 0 ? x[i] : -x[i]);
            mean_square += x[i] * x[i];
        }
        mean /= double(n);
        alternating /= double(n);
        mean_square /= double(n);
        const std::vector<double> P = power_spectrum(x);
        CHECK_EQ(P.size(), n / 2 + 1);
        double total = 0.0;
        for (double p : P) total += p;
        CHECK_NEAR(total, mean_square, 1e-11);
        CHECK_NEAR(P[0], mean * mean, 1e-11);
        CHECK_NEAR(P[n / 2], alternating * alternating, 1e-11);
    }
    const std::vector<double> alt = power_spectrum({1.0, -1.0, 1.0, -1.0});
    CHECK_NEAR(alt[0], 0.0, 1e-12);
    CHECK_NEAR(alt[1], 0.0, 1e-12);
    CHECK_NEAR(alt[2], 1.0, 1e-12);
}

TEST(convolution_matches_the_defining_sum) {
    const std::size_t sizes[][2] = {{1, 1}, {1, 5}, {5, 1}, {2, 3}, {4, 5}, {8, 9}, {8, 8}, {17, 16},
                                    {33, 32}, {50, 7}, {100, 100}, {1000, 25}, {129, 128}};
    for (const auto& pair : sizes) {
        const std::vector<double> a = reals(pair[0], 11 * pair[0] + pair[1]);
        const std::vector<double> b = reals(pair[1], 13 * pair[1] + pair[0]);
        const std::vector<double> want = slow_convolve(a, b);
        const std::vector<double> got = convolve(a, b);
        CHECK_EQ(got.size(), want.size());
        for (std::size_t i = 0; i < want.size(); ++i) CHECK_NEAR(got[i], want[i], 1e-9);
    }
}

TEST(empty_inputs_give_empty_results) {
    const std::vector<double> none, some{1.0, 2.0, 3.0};
    CHECK(convolve(none, some).empty());
    CHECK(convolve(some, none).empty());
    CHECK(convolve(none, none).empty());
    CHECK(correlate(none, some).empty());
    CHECK(correlate(some, none).empty());
    CHECK(autocorrelate(none).empty());
    CHECK(convolve_exact({}, {1, 2}).empty());
    CHECK(convolve_exact({}, {}).empty());
    const std::vector<double> single = convolve({3.0}, {-2.0});
    CHECK_EQ(single.size(), std::size_t(1));
    CHECK_NEAR(single[0], -6.0, 1e-12);
    CHECK_NEAR(autocorrelate({-4.0})[0], 16.0, 1e-12);
}

TEST(correlation_lags_are_laid_out_as_documented) {
    const std::vector<double> r = correlate({1.0, 2.0, 3.0}, {0.0, 1.0});
    CHECK_EQ(r.size(), std::size_t(4));
    const double want[4] = {1.0, 2.0, 3.0, 0.0};
    for (std::size_t j = 0; j < 4; ++j) CHECK_NEAR(r[j], want[j], 1e-9);
    const std::vector<double> q = correlate({0.0, 1.0}, {1.0, 2.0, 3.0});
    const double want_q[4] = {0.0, 3.0, 2.0, 1.0};
    for (std::size_t j = 0; j < 4; ++j) CHECK_NEAR(q[j], want_q[j], 1e-9);
    // A pattern is found at the lag where it sits.
    std::vector<double> signal(40, 0.0);
    const std::vector<double> pattern{1.0, -2.0, 3.0, 0.5};
    for (std::size_t i = 0; i < 4; ++i) signal[17 + i] = pattern[i];
    const std::vector<double> c = correlate(signal, pattern);
    std::size_t best = 0;
    for (std::size_t j = 1; j < c.size(); ++j)
        if (c[j] > c[best]) best = j;
    CHECK_EQ(best, std::size_t(17 + 3));
    CHECK_NEAR(c[best], 14.25, 1e-9);
}

TEST(correlation_matches_the_defining_sum) {
    const std::vector<double> a = reals(37, 5), b = reals(12, 6);
    const std::vector<double> r = correlate(a, b);
    CHECK_EQ(r.size(), std::size_t(48));
    for (std::size_t j = 0; j < r.size(); ++j) {
        const long lag = long(j) - 11;
        long double want = 0.0L;
        for (long n = 0; n < 12; ++n) {
            const long at = n + lag;
            if (at >= 0 && at < 37) want += static_cast<long double>(a[at]) * b[n];
        }
        CHECK_NEAR(r[j], static_cast<double>(want), 1e-9);
    }
}

TEST(autocorrelation_does_not_wrap_around) {
    const std::vector<double> r = autocorrelate({1.0, 2.0, 3.0, 4.0});
    const double want[4] = {30.0, 20.0, 11.0, 4.0};
    for (std::size_t lag = 0; lag < 4; ++lag) CHECK_NEAR(r[lag], want[lag], 1e-9);
    for (std::size_t n : {1u, 2u, 3u, 5u, 8u, 31u, 64u, 100u}) {
        const std::vector<double> x = reals(n, 900 + n);
        const std::vector<double> got = autocorrelate(x);
        CHECK_EQ(got.size(), n);
        for (std::size_t lag = 0; lag < n; ++lag) {
            long double sum = 0.0L;
            for (std::size_t m = 0; m + lag < n; ++m) sum += static_cast<long double>(x[m + lag]) * x[m];
            CHECK_NEAR(got[lag], static_cast<double>(sum), 1e-9);
        }
    }
}

TEST(integer_convolution_is_exact) {
    for (std::size_t n : {3u, 60u, 700u}) {
        Lcg g(n);
        std::vector<std::int64_t> a(n), b(n / 2 + 2);
        for (auto& v : a) v = std::int64_t(g.next() % 2001) - 1000;
        for (auto& v : b) v = std::int64_t(g.next() % 2001) - 1000;
        const std::vector<std::int64_t> got = convolve_exact(a, b);
        CHECK_EQ(got.size(), a.size() + b.size() - 1);
        std::vector<std::int64_t> want(got.size(), 0);
        for (std::size_t i = 0; i < a.size(); ++i)
            for (std::size_t j = 0; j < b.size(); ++j) want[i + j] += a[i] * b[j];
        for (std::size_t i = 0; i < want.size(); ++i) CHECK_EQ(got[i], want[i]);
    }
    const std::vector<std::int64_t> small = convolve_exact({1, -2, 3}, {-4, 5});
    const std::int64_t want_small[4] = {-4, 13, -22, 15};
    for (std::size_t i = 0; i < 4; ++i) CHECK_EQ(small[i], want_small[i]);
}

TEST(bin_layout_for_odd_and_tiny_lengths) {
    const std::vector<double> f = fft_frequencies(5, 10.0);
    const double want[5] = {0.0, 2.0, 4.0, -4.0, -2.0};
    for (std::size_t k = 0; k < 5; ++k) CHECK_NEAR(f[k], want[k], 1e-12);
    const std::vector<double> shifted = fftshift(f);
    for (std::size_t k = 0; k < 5; ++k) CHECK_NEAR(shifted[k], 2.0 * double(k) - 4.0, 1e-12);
    for (std::size_t n : {1u, 2u, 3u, 5u, 6u, 7u, 9u, 16u}) {
        std::vector<double> v(n);
        for (std::size_t i = 0; i < n; ++i) v[i] = double(i) + 0.5;
        const std::vector<double> there = ifftshift(fftshift(v)), back = fftshift(ifftshift(v));
        for (std::size_t i = 0; i < n; ++i) {
            CHECK_EQ(there[i], v[i]);
            CHECK_EQ(back[i], v[i]);
        }
        const std::vector<double> ordered = fftshift(fft_frequencies(n, double(n)));
        for (std::size_t i = 1; i < n; ++i) CHECK(ordered[i] > ordered[i - 1]);
    }
    const double want7[7] = {4.5, 5.5, 6.5, 0.5, 1.5, 2.5, 3.5};
    const double inv7[7] = {3.5, 4.5, 5.5, 6.5, 0.5, 1.5, 2.5};
    const std::vector<double> v7{0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5};
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK_EQ(fftshift(v7)[i], want7[i]);
        CHECK_EQ(ifftshift(v7)[i], inv7[i]);
    }
    CHECK(fft_frequencies(0, 1.0).empty());
    CHECK(fftshift({}).empty());
    CHECK_NEAR(fft_frequencies(6, 12.0)[3], -6.0, 1e-12);
    CHECK_NEAR(fft_frequencies(1, 3.0)[0], 0.0, 1e-12);
    const std::vector<double> r = rfft_frequencies(7, 7.0);
    CHECK_EQ(r.size(), std::size_t(4));
    CHECK_NEAR(r[3], 3.0, 1e-12);
    CHECK_EQ(throws<std::invalid_argument>([] { rfft_frequencies(0, 1.0); }), 1);
    const std::vector<double> p = hann_window(4, true);
    const double want_p[4] = {0.0, 0.5, 1.0, 0.5};
    for (std::size_t i = 0; i < 4; ++i) CHECK_NEAR(p[i], want_p[i], 1e-12);
    const std::vector<double> s = hann_window(5, false);
    const double want_s[5] = {0.0, 0.5, 1.0, 0.5, 0.0};
    for (std::size_t i = 0; i < 5; ++i) CHECK_NEAR(s[i], want_s[i], 1e-12);
    CHECK_EQ(hann_window(1, true)[0], 1.0);
    CHECK_EQ(hann_window(1, false)[0], 1.0);
    CHECK(hann_window(0, true).empty());
}

TEST(sizes_and_rejected_lengths) {
    CHECK_EQ(next_pow2(0), std::size_t(1));
    CHECK_EQ(next_pow2(1), std::size_t(1));
    CHECK_EQ(next_pow2(2), std::size_t(2));
    CHECK_EQ(next_pow2(3), std::size_t(4));
    CHECK_EQ(next_pow2(1024), std::size_t(1024));
    CHECK_EQ(next_pow2(1025), std::size_t(2048));
    const std::size_t top = (static_cast<std::size_t>(-1) >> 1) + 1;
    CHECK_EQ(next_pow2(top), top);
    int n = 0;
    n += throws<std::length_error>([&] { next_pow2(top + 1); });
    n += throws<std::invalid_argument>([] {
        std::vector<Complex> a;
        fft(a, false);
    });
    n += throws<std::invalid_argument>([] {
        std::vector<Complex> a(12);
        fft(a, true);
    });
    n += throws<std::invalid_argument>([] { rfft({}); });
    n += throws<std::invalid_argument>([] { power_spectrum({1.0, 2.0, 3.0, 4.0, 5.0}); });
    n += throws<std::invalid_argument>([] { power_spectrum({}); });
    CHECK_EQ(n, 6);
}

TEST_MAIN

