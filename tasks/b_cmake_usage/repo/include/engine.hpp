#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "vec.hpp"

#ifdef ENGINE_WIDE_IDS
using EntityId = std::uint64_t;
#else
using EntityId = std::uint32_t;
#endif

struct Entity {
    EntityId id;
    std::uint32_t flags;
    Vec2 pos;
    Vec2 vel;
};

class World {
public:
    // Adds an entity and returns its id. The first id is 0x100000001.
    EntityId spawn(Vec2 pos, Vec2 vel, std::uint32_t flags = 0);

    // Moves every entity by vel * dt.
    void step(double dt);

    std::span<const Entity> entities() const { return items_; }

    // Sum of the length of every entity's velocity.
    double total_speed() const;

private:
    std::vector<Entity> items_;
    std::uint64_t next_id_ = 0x100000001ull;
};
