#include "world.hpp"

#include <algorithm>

Handle World::add(const std::string& name, int level) { return entities_.emplace(Entity{name, level}); }

bool World::remove(Handle entity) {
    if (!entities_.alive(entity)) return false;
    std::vector<Handle> doomed;
    links_.for_each([&](Handle handle, const Link& link) {
        if (link.from == entity || link.to == entity) doomed.push_back(handle);
    });
    for (const Handle handle : doomed) links_.remove(handle);
    return entities_.remove(entity);
}

Handle World::connect(Handle a, Handle b, int weight) {
    if (!entities_.alive(a) || !entities_.alive(b) || a == b) return Handle{};
    Handle existing{};
    links_.for_each([&](Handle handle, const Link& link) {
        if ((link.from == a && link.to == b) || (link.from == b && link.to == a)) existing = handle;
    });
    if (existing != Handle{}) return existing;
    return links_.emplace(a, b, weight);
}

int World::weight_between(Handle a, Handle b) const {
    int weight = 0;
    links_.for_each([&](Handle, const Link& link) {
        if ((link.from == a && link.to == b) || (link.from == b && link.to == a)) weight = link.weight;
    });
    return weight;
}

std::vector<std::string> World::neighbours(Handle entity) const {
    if (!entities_.alive(entity)) throw StaleHandle();
    std::vector<std::string> names;
    links_.for_each([&](Handle, const Link& link) {
        if (link.from == entity) names.push_back(entities_.get(link.to).name);
        if (link.to == entity) names.push_back(entities_.get(link.from).name);
    });
    std::sort(names.begin(), names.end());
    return names;
}

std::string World::dump() const {
    std::string out;
    entities_.for_each([&](Handle, const Entity& entity) {
        out += entity.name + "(" + std::to_string(entity.level) + ")\n";
    });
    links_.for_each([&](Handle, const Link& link) {
        out += entities_.get(link.from).name + "-" + entities_.get(link.to).name + ":" +
               std::to_string(link.weight) + "\n";
    });
    return out;
}
