#include <string>

#include "mini_test.hpp"
#include "parhist.hpp"
#include "parreduce.hpp"

// 0.5, 1.5, ..., 7.5, 0.5, ... : one value per unit bin of [0, 8], in turn.
static std::vector<double> sawtooth(std::size_t n) {
    std::vector<double> v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = double(i % 8) + 0.5;
    return v;
}

TEST(histogram_single_thread) {
    Histogram h = parallel_histogram(sawtooth(80), 0.0, 8.0, 8, 1);
    CHECK_EQ(h.counts.size(), std::size_t(8));
    for (std::size_t b = 0; b < 8; ++b) CHECK_EQ(h.counts[b], std::uint64_t(10));
    CHECK_EQ(h.dropped, std::uint64_t(0));
}

TEST(histogram_four_threads_even_split) {
    Histogram h = parallel_histogram(sawtooth(4000), 0.0, 8.0, 8, 4);
    for (std::size_t b = 0; b < 8; ++b) CHECK_EQ(h.counts[b], std::uint64_t(500));
    CHECK_EQ(h.dropped, std::uint64_t(0));
}

TEST(histogram_uneven_split) {
    Histogram h = parallel_histogram(sawtooth(1003), 0.0, 8.0, 8, 4);
    for (std::size_t b = 0; b < 8; ++b) CHECK_EQ(h.counts[b], std::uint64_t(b < 3 ? 126 : 125));
}

TEST(chunk_ranges_cover_ten_items) {
    CHECK_EQ(chunk_range(10, 3, 0).first, std::size_t(0));
    CHECK_EQ(chunk_range(10, 3, 0).second, std::size_t(4));
    CHECK_EQ(chunk_range(10, 3, 1).first, std::size_t(4));
    CHECK_EQ(chunk_range(10, 3, 1).second, std::size_t(7));
    CHECK_EQ(chunk_range(10, 3, 2).first, std::size_t(7));
    CHECK_EQ(chunk_range(10, 3, 2).second, std::size_t(10));
}

TEST(reduce_sum_even_split) {
    std::vector<long> in(1000);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = long(i) + 1;
    CHECK_EQ(parallel_reduce(in, 0L, [](long a, long b) { return a + b; }, 4), 500500L);
}

TEST(reduce_concatenates_in_order) {
    const std::vector<std::string> in{"a", "b", "c", "d", "e", "f", "g", "h"};
    auto join = [](const std::string& x, const std::string& y) { return x + y; };
    CHECK_EQ(parallel_reduce(in, std::string(), join, 4), std::string("abcdefgh"));
}

TEST_MAIN
