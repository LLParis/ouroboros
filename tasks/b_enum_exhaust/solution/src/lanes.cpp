#include <cstddef>

#include "parcel.hpp"

bool has_room(const std::vector<int>& lane, int capacity) {
    if (capacity <= 0) return false;
    return lane.size() < static_cast<std::size_t>(capacity);
}

int count_at(const std::vector<Stage>& stages, Stage stage) {
    int count = 0;
    for (const Stage each : stages) {
        if (each == stage) ++count;
    }
    return count;
}

int last_over(const std::vector<int>& grams, int limit) {
    for (std::size_t i = grams.size(); i > 0; --i) {
        if (grams[i - 1] > limit) return static_cast<int>(i - 1);
    }
    return -1;
}
