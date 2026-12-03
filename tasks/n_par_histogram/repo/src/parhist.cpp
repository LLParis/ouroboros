#include "parhist.hpp"

#include <cmath>
#include <stdexcept>
#include <thread>

std::pair<std::size_t, std::size_t> chunk_range(std::size_t n, std::size_t parts, std::size_t index) {
    if (parts == 0 || index >= parts) throw std::invalid_argument("bad chunk index");
    const std::size_t size = n / parts;
    return {index * size, (index + 1) * size};
}

Histogram parallel_histogram(const std::vector<double>& data, double lo, double hi, std::size_t bins,
                             std::size_t threads) {
    if (threads == 0 || bins == 0) throw std::invalid_argument("threads and bins must be positive");
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(lo < hi)) throw std::invalid_argument("need finite lo < hi");
    Histogram result;
    result.counts.assign(bins, 0);
    const double width = (hi - lo) / static_cast<double>(bins);
    std::vector<std::thread> workers;
    workers.reserve(threads);
    for (std::size_t id = 0; id < threads; ++id) {
        workers.emplace_back([&, id] {
            const auto [first, last] = chunk_range(data.size(), threads, id);
            for (std::size_t i = first; i < last; ++i) {
                const double v = data[i];
                if (!(v >= lo) || v >= hi) {
                    ++result.dropped;
                    continue;
                }
                const std::size_t bin = static_cast<std::size_t>((v - lo) / width);
                ++result.counts[bin];
            }
        });
    }
    for (std::thread& w : workers) w.join();
    return result;
}
