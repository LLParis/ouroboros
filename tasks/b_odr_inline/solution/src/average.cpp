#include "dial.hpp"

namespace {
// num / den to the nearest whole number, halves up.
int nearest_ratio(int num, int den) { return (2 * num + den) / (2 * den); }
}  // namespace

int average_reading(const std::vector<int>& raw) {
    if (raw.empty()) return 0;
    int sum = 0;
    for (int value : raw) sum += clamp_reading(value);
    return nearest_ratio(sum, static_cast<int>(raw.size()));
}
