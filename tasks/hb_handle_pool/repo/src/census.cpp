#include "census.hpp"

int degree(const World& world, Handle entity) {
    if (!world.has(entity)) return 0;
    return static_cast<int>(world.neighbours(entity).size());
}

std::string busiest(const World& world, const std::vector<Handle>& entities) {
    std::string best;
    int most = -1;
    for (const Handle entity : entities) {
        if (!world.has(entity)) continue;
        const int links = degree(world, entity);
        const std::string& name = world.entity(entity).name;
        if (links > most || (links == most && name < best)) {
            most = links;
            best = name;
        }
    }
    return best;
}

int path_weight(const World& world, const std::vector<Handle>& path) {
    int total = 0;
    for (std::size_t i = 1; i < path.size(); ++i) {
        const int weight = world.weight_between(path[i - 1], path[i]);
        if (weight == 0) return -1;
        total += weight;
    }
    return total;
}
