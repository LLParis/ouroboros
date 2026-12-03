#include <cstddef>

#include "shop.hpp"

int best_index(const std::vector<int>& values) {
    int best = -1;
    int best_value = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (best < 0 || values[i] > best_value) {
            best = static_cast<int>(i);
            best_value = values[i];
        }
    }
    return best;
}
