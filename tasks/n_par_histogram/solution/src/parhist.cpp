#include "parhist.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <thread>

std::pair<std::size_t, std::size_t> chunk_range(std::size_t n, std::size_t parts, std::size_t index) {
    if (parts == 0 || index >= parts) throw std::invalid_argument("bad chunk index");
    const std::size_t size = n / parts, extra = n % parts;
    const std::size_t first = index * size + std::min(index, extra);
    return {first, first + size + (index < extra ? 1 : 0)};
}

Histogram parallel_histogram(const std::vector<double>& data, double lo, double hi, std::size_t bins,
                             std::size_t threads) {
    if (threads == 0 || bins == 0) throw std::invalid_argument("threads and bins must be positive");
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(lo < hi)) throw std::invalid_argument("need finite lo < hi");
    const double width = (hi - lo) / static_cast<double>(bins);
    std::vector<Histogram> local(threads);
    for (Histogram& h : local) h.counts.assign(bins, 0);
    std::vector<std::thread> workers;
    workers.reserve(threads);
    for (std::size_t id = 0; id < threads; ++id) {
        workers.emplace_back([&, id] {
            Histogram& mine = local[id];
            const auto [first, last] = chunk_range(data.size(), threads, id);
            for (std::size_t i = first; i < last; ++i) {
                const double v = data[i];
                if (!(v >= lo) || v > hi) {
                    ++mine.dropped;
                    continue;
                }
                std::size_t bin = static_cast<std::size_t>((v - lo) / width);
                if (bin >= bins) bin = bins - 1;
                ++mine.counts[bin];
            }
        });
    }
    for (std::thread& w : workers) w.join();
    Histogram result;
    result.counts.assign(bins, 0);
    for (const Histogram& h : local) {
        result.dropped += h.dropped;
        for (std::size_t b = 0; b < bins; ++b) result.counts[b] += h.counts[b];
    }
    return result;
}
