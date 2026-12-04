#include "locate.hpp"

#include <algorithm>
#include <stdexcept>

std::size_t locate(const std::vector<double>& x, double t) {
    if (x.size() < 2) throw std::invalid_argument("locate: need at least two knots");
    // Only the first n - 1 knots can start a segment.
    const auto it = std::upper_bound(x.begin(), x.end() - 1, t);
    if (it == x.begin()) return 0;
    return static_cast<std::size_t>(it - x.begin()) - 1;
}

