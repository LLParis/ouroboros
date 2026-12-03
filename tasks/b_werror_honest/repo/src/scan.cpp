#include <cstddef>

#include "shop.hpp"

int best_index(const std::vector<int>& values) {
    int best;
    int best_value = 0;
    bool seen = false;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (!seen || values[i] > best_value) {
            best = static_cast<int>(i);
            best_value = values[i];
            seen = true;
        }
    }
    return best;
}
