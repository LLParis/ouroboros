#include "store.hpp"

std::vector<std::uint64_t> ids_with_tag(const Store& store, std::uint32_t tag) {
    std::vector<std::uint64_t> ids;
    for (const Record& r : store.records()) {
        for (std::uint32_t i = 0; i < r.tag_count && i < MAX_TAGS; ++i) {
            if (r.tags[i] == tag) {
                ids.push_back(r.id);
                break;
            }
        }
    }
    return ids;
}

double total_score(const Store& store) {
    double sum = 0.0;
    for (const Record& r : store.records()) sum += r.score;
    return sum;
}
