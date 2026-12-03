#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Splits the index range [0, n) into `parts` contiguous chunks that together
// cover every index exactly once, in order. Chunk sizes differ by at most one
// and the first n % parts chunks are the larger ones. Returns the half-open
// range [first, last) of chunk `index`; a chunk is empty when there are fewer
// items than parts and its turn comes after the last item. Throws
// std::invalid_argument if parts is 0 or index >= parts.
std::pair<std::size_t, std::size_t> chunk_range(std::size_t n, std::size_t parts, std::size_t index);

struct Histogram {
    std::vector<std::uint64_t> counts;  // one entry per bin
    std::uint64_t dropped = 0;          // values that belong to no bin
};

// Counts `data` into `bins` equal bins over [lo, hi] with `threads` threads;
// thread i scans chunk_range(data.size(), threads, i). With
// width = (hi - lo) / bins:
//   - a value v with lo <= v < hi goes to bin floor((v - lo) / width), capped
//     at the last bin in case rounding lands past it; so a value that sits on
//     an edge between two bins belongs to the upper one
//   - v == hi goes to the last bin: the top edge of the range is inclusive
//   - everything else (below lo, above hi, NaN) is counted in `dropped`
// The counts and `dropped` therefore add up to data.size(), and the result
// does not depend on the number of threads. The function must be free of
// data races. Throws std::invalid_argument if threads or bins is 0, or unless
// lo and hi are finite with lo < hi.
Histogram parallel_histogram(const std::vector<double>& data, double lo, double hi, std::size_t bins,
                             std::size_t threads);
