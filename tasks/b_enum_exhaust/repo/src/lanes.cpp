#include <cstddef>

#include "parcel.hpp"

bool has_room(const std::vector<int>& lane, int capacity) { return lane.size() < capacity; }

int count_at(const std::vector<Stage>& stages, Stage stage) {
    int count = 0;
    for (int i = 0; i < stages.size(); ++i) {
        if (stages[i] == stage) ++count;
    }
    return count;
}

int last_over(const std::vector<int>& grams, int limit) {
    for (std::size_t i = grams.size() - 1; i >= 0; --i) {
        if (grams[i] > limit) return static_cast<int>(i);
    }
    return -1;
}
