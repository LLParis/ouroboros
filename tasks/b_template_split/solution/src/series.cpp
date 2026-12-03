#include "series.hpp"

#include <cstdio>
#include <stdexcept>

std::string two_decimals(double value) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.2f", value);
    return buf;
}

void series_detail::require_samples(std::size_t count) {
    if (count == 0) throw std::domain_error("the series has no samples");
}
