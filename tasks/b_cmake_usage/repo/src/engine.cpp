#include "engine.hpp"

EntityId World::spawn(Vec2 pos, Vec2 vel, std::uint32_t flags) {
    const EntityId id = static_cast<EntityId>(next_id_++);
    items_.push_back(Entity{id, flags, pos, vel});
    return id;
}

void World::step(double dt) {
    for (Entity& e : items_) {
        e.pos = add_scaled(e.pos, e.vel, dt);
    }
}

double World::total_speed() const {
    double sum = 0.0;
    for (const Entity& e : items_) {
        sum += length(e.vel);
    }
    return sum;
}
