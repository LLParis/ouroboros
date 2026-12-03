#include <numbers>
#include <random>
#include <stdexcept>

#include "fft.hpp"
#include "mini_test.hpp"

static std::vector<double> random_real(std::size_t n, unsigned seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-1.0, 1.0);
    std::vector<double> x(n);
    for (double& v : x) v = value(gen);
    return x;
}

static std::vector<cd> direct(const std::vector<cd>& x, double sign) {
    const std::size_t n = x.size();
    std::vector<cd> out(n, 0.0);
    for (std::size_t k = 0; k < n; ++k) {
        for (std::size_t j = 0; j < n; ++j) {
            out[k] += x[j] * std::polar(1.0, sign * 2.0 * std::numbers::pi * double(j * k) / double(n));
        }
    }
    return out;
}

static std::vector<double> direct_convolve(const std::vector<double>& a, const std::vector<double>& b) {
    std::vector<double> out(a.size() + b.size() - 1, 0.0);
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t j = 0; j < b.size(); ++j) out[i + j] += a[i] * b[j];
    return out;
}

TEST(complex_forward_and_inverse_match_direct) {
    for (std::size_t n = 1; n <= 256; n *= 2) {
        std::vector<double> re = random_real(n, unsigned(n)), im = random_real(n, unsigned(n + 1000));
        std::vector<cd> x(n);
        for (std::size_t j = 0; j < n; ++j) x[j] = cd(re[j], im[j]);
        std::vector<cd> f = x, g = x, df = direct(x, -1.0), dg = direct(x, 1.0);
        fft(f, false);
        fft(g, true);
        for (std::size_t k = 0; k < n; ++k) {
            CHECK(std::abs(f[k] - df[k]) < 1e-9);
            CHECK(std::abs(g[k] - dg[k] / double(n)) < 1e-9);
        }
    }
}

TEST(rfft_matches_direct_all_lengths) {
    for (std::size_t n = 2; n <= 1024; n *= 2) {
        std::vector<double> x = random_real(n, unsigned(n + 5));
        std::vector<cd> s = rfft(x), d = direct(std::vector<cd>(x.begin(), x.end()), -1.0);
        CHECK_EQ(s.size(), n / 2 + 1);
        for (std::size_t k = 0; k <= n / 2; ++k) CHECK(std::abs(s[k] - d[k]) < 1e-9);
    }
}

TEST(irfft_inverts_a_direct_spectrum) {
    for (std::size_t n = 2; n <= 512; n *= 2) {
        std::vector<double> x = random_real(n, unsigned(n + 9));
        std::vector<cd> d = direct(std::vector<cd>(x.begin(), x.end()), -1.0);
        d.resize(n / 2 + 1);
        std::vector<double> back = irfft(d, n);
        for (std::size_t j = 0; j < n; ++j) CHECK_NEAR(back[j], x[j], 1e-9);
    }
}

TEST(long_real_round_trip) {
    std::vector<double> x = random_real(1 << 14, 77);
    std::vector<double> back = irfft(rfft(x), x.size());
    for (std::size_t j = 0; j < x.size(); ++j) CHECK_NEAR(back[j], x[j], 1e-9);
}

TEST(convolve_short_first_input) {
    std::vector<double> a = random_real(3, 21), b = random_real(40, 22);
    std::vector<double> c = convolve(a, b), d = direct_convolve(a, b);
    CHECK_EQ(c.size(), d.size());
    for (std::size_t i = 0; i < d.size(); ++i) CHECK_NEAR(c[i], d[i], 1e-9);
}

TEST(convolve_many_shapes) {
    for (auto [p, q] : {std::pair<std::size_t, std::size_t>{1, 1}, {1, 7}, {7, 1}, {5, 4}, {4, 5}, {16, 17}, {33, 2}, {2, 33}, {100, 100}}) {
        std::vector<double> a = random_real(p, unsigned(p * 31 + q)), b = random_real(q, unsigned(q * 37 + p));
        std::vector<double> c = convolve(a, b), d = direct_convolve(a, b);
        CHECK_EQ(c.size(), d.size());
        for (std::size_t i = 0; i < d.size(); ++i) CHECK_NEAR(c[i], d[i], 1e-9);
    }
}

TEST(convolve_empty) {
    CHECK(convolve({}, {1.0, 2.0}).empty());
    CHECK(convolve({1.0}, {}).empty());
}

TEST(rejects_bad_lengths) {
    int threw = 0;
    std::vector<cd> none, six(6);
    for (auto* v : {&none, &six}) {
        try {
            fft(*v, false);
        } catch (const std::invalid_argument&) {
            ++threw;
        }
    }
    for (std::size_t n : {1u, 3u, 12u}) {
        try {
            rfft(std::vector<double>(n, 1.0));
        } catch (const std::invalid_argument&) {
            ++threw;
        }
    }
    try {
        irfft(std::vector<cd>(4), 8);
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    try {
        irfft(std::vector<cd>(4), 6);
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 7);
}

TEST_MAIN
