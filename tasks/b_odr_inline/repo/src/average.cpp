#include "dial.hpp"

// num / den as a whole number.
inline int ratio(int num, int den) { return (2 * num + den) / (2 * den); }

int average_reading(const std::vector<int>& raw) {
    if (raw.empty()) return 0;
    int sum = 0;
    for (int value : raw) sum += clamp_reading(value);
    return ratio(sum, static_cast<int>(raw.size()));
}
