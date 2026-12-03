#include <limits>
#include <stdexcept>
#include <string>

#include "mini_test.hpp"
#include "parhist.hpp"
#include "parreduce.hpp"

// Multiples of 1/64 in [-1, 9), in a fixed scrambled order.
static std::vector<double> scrambled(std::size_t n) {
    std::vector<double> v(n);
    std::uint64_t s = 12345;
    for (std::size_t i = 0; i < n; ++i) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        v[i] = double((s >> 33) % 640) / 64.0 - 1.0;
    }
    return v;
}

TEST(histogram_matches_serial_count) {
    const std::vector<double> data = scrambled(100003);
    std::vector<std::uint64_t> want(16, 0);
    std::uint64_t dropped = 0;
    for (double v : data) {
        if (v >= 0.0 && v < 8.0) {
            ++want[std::size_t(v * 2.0)];
        } else if (v == 8.0) {
            ++want[15];
        } else {
            ++dropped;
        }
    }
    for (std::size_t threads : {1u, 2u, 3u, 7u, 16u}) {
        Histogram h = parallel_histogram(data, 0.0, 8.0, 16, threads);
        CHECK_EQ(h.counts.size(), std::size_t(16));
        std::uint64_t total = h.dropped;
        for (std::size_t b = 0; b < 16; ++b) {
            CHECK_EQ(h.counts[b], want[b]);
            total += h.counts[b];
        }
        CHECK_EQ(h.dropped, dropped);
        CHECK_EQ(total, std::uint64_t(100003));
    }
}

TEST(top_edge_belongs_to_the_last_bin) {
    Histogram h = parallel_histogram({0.0, 8.0, 8.0, 7.999, 4.0}, 0.0, 8.0, 8, 2);
    CHECK_EQ(h.counts[0], std::uint64_t(1));
    CHECK_EQ(h.counts[4], std::uint64_t(1));
    CHECK_EQ(h.counts[7], std::uint64_t(3));
    CHECK_EQ(h.dropped, std::uint64_t(0));
    Histogram thirds = parallel_histogram({1.0, std::nextafter(1.0, 0.0), 0.5}, 0.0, 1.0, 3, 1);
    CHECK_EQ(thirds.counts[2], std::uint64_t(2));
    CHECK_EQ(thirds.counts[1], std::uint64_t(1));
    CHECK_EQ(thirds.dropped, std::uint64_t(0));
    Histogram one = parallel_histogram({-3.0, 5.0, 5.0}, -3.0, 5.0, 1, 3);
    CHECK_EQ(one.counts[0], std::uint64_t(3));
}

TEST(interior_edges_belong_to_the_upper_bin) {
    Histogram h = parallel_histogram({1.0, 2.0, 2.0, 3.0, 0.0}, 0.0, 4.0, 4, 2);
    CHECK_EQ(h.counts[0], std::uint64_t(1));
    CHECK_EQ(h.counts[1], std::uint64_t(1));
    CHECK_EQ(h.counts[2], std::uint64_t(2));
    CHECK_EQ(h.counts[3], std::uint64_t(1));
    Histogram signedrange = parallel_histogram({-2.0, -1.0, 0.0, 1.0, 1.5, -0.25}, -2.0, 2.0, 4, 3);
    CHECK_EQ(signedrange.counts[0], std::uint64_t(1));
    CHECK_EQ(signedrange.counts[1], std::uint64_t(2));
    CHECK_EQ(signedrange.counts[2], std::uint64_t(1));
    CHECK_EQ(signedrange.counts[3], std::uint64_t(2));
}

TEST(values_outside_and_nan_are_dropped) {
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    Histogram h = parallel_histogram({-0.001, 8.001, nan, inf, -inf, 4.0}, 0.0, 8.0, 8, 3);
    CHECK_EQ(h.dropped, std::uint64_t(5));
    CHECK_EQ(h.counts[4], std::uint64_t(1));
    std::uint64_t total = 0;
    for (std::uint64_t c : h.counts) total += c;
    CHECK_EQ(total, std::uint64_t(1));
    Histogram none = parallel_histogram({}, 0.0, 1.0, 4, 5);
    CHECK_EQ(none.counts.size(), std::size_t(4));
    CHECK_EQ(none.dropped, std::uint64_t(0));
    CHECK_EQ(none.counts[0] + none.counts[1] + none.counts[2] + none.counts[3], std::uint64_t(0));
}

TEST(chunk_ranges_partition_everything) {
    for (std::size_t n = 0; n <= 40; ++n) {
        for (std::size_t parts = 1; parts <= 9; ++parts) {
            std::size_t next = 0, previous = n + 1;
            for (std::size_t i = 0; i < parts; ++i) {
                const auto [first, last] = chunk_range(n, parts, i);
                CHECK_EQ(first, next);
                CHECK(last >= first);
                const std::size_t size = last - first;
                CHECK(size == n / parts || size == n / parts + 1);
                CHECK(size <= previous);
                previous = size;
                next = last;
            }
            CHECK_EQ(next, n);
        }
    }
    CHECK_EQ(chunk_range(1003, 4, 2).second - chunk_range(1003, 4, 2).first, std::size_t(251));
    CHECK_EQ(chunk_range(1003, 4, 3).first, std::size_t(753));
    CHECK_EQ(chunk_range(1003, 4, 3).second, std::size_t(1003));
    CHECK_EQ(chunk_range(2, 5, 4).first, chunk_range(2, 5, 4).second);
}

TEST(reduce_uses_init_exactly_once) {
    std::vector<long> in(10);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = long(i) + 1;
    auto plus = [](long a, long b) { return a + b; };
    auto mul = [](long a, long b) { return a * b; };
    for (std::size_t threads : {1u, 2u, 4u, 10u}) {
        CHECK_EQ(parallel_reduce(in, 100L, plus, threads), 155L);
        CHECK_EQ(parallel_reduce(std::vector<long>{1, 2, 3, 4, 5}, 2L, mul, threads), 240L);
    }
}

TEST(reduce_handles_short_and_empty_inputs) {
    auto join = [](const std::string& x, const std::string& y) { return x + y; };
    const std::vector<std::string> two{"x", "y"}, none;
    CHECK_EQ(parallel_reduce(two, std::string(">"), join, 8), std::string(">xy"));
    CHECK_EQ(parallel_reduce(none, std::string("seed"), join, 5), std::string("seed"));
    CHECK_EQ(parallel_reduce(std::vector<std::string>{"only"}, std::string("#"), join, 3), std::string("#only"));
    const std::vector<std::string> seven{"a", "b", "c", "d", "e", "f", "g"};
    for (std::size_t threads : {1u, 2u, 3u, 5u, 7u, 12u}) {
        CHECK_EQ(parallel_reduce(seven, std::string("<"), join, threads), std::string("<abcdefg"));
    }
}

// x -> a * x + b modulo a prime; composing two of them is associative but not
// commutative.
struct Affine {
    long a, b;
};
static const long kPrime = 1000003;
static Affine then(const Affine& f, const Affine& g) {
    return {f.a * g.a % kPrime, (g.a * f.b + g.b) % kPrime};
}

TEST(reduce_matches_serial_fold) {
    for (std::size_t n : {1u, 2u, 5u, 64u, 1000u, 1003u}) {
        std::vector<Affine> in(n);
        for (std::size_t i = 0; i < n; ++i) in[i] = {long(i * 7 % 11) + 2, long(i * 13 % 17) + 1};
        const Affine init{3, 7};
        Affine want = init;
        for (const Affine& f : in) want = then(want, f);
        for (std::size_t threads : {1u, 2u, 3u, 8u, 13u}) {
            const Affine got = parallel_reduce(in, init, then, threads);
            CHECK_EQ(got.a, want.a);
            CHECK_EQ(got.b, want.b);
        }
    }
}

template <class Fn>
static int rejects(Fn fn) {
    try {
        fn();
    } catch (const std::invalid_argument&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(rejects_bad_arguments) {
    const std::vector<double> data{0.5, 1.5};
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    int n = 0;
    n += rejects([&] { parallel_histogram(data, 0.0, 2.0, 2, 0); });
    n += rejects([&] { parallel_histogram(data, 0.0, 2.0, 0, 2); });
    n += rejects([&] { parallel_histogram(data, 2.0, 2.0, 2, 2); });
    n += rejects([&] { parallel_histogram(data, 3.0, 2.0, 2, 2); });
    n += rejects([&] { parallel_histogram(data, nan, 2.0, 2, 2); });
    n += rejects([&] { parallel_histogram(data, 0.0, inf, 2, 2); });
    n += rejects([&] { chunk_range(5, 0, 0); });
    n += rejects([&] { chunk_range(5, 2, 2); });
    n += rejects([&] { parallel_reduce(data, 0.0, [](double a, double b) { return a + b; }, 0); });
    CHECK_EQ(n, 9);
}

TEST_MAIN
