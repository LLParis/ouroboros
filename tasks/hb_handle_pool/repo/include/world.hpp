#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "pool.hpp"

struct Entity {
    std::string name;
    int level = 0;
};

// A link is known by its handle and is never copied.
struct Link {
    Handle from;
    Handle to;
    int weight;

    Link(Handle a, Handle b, int w) : from(a), to(b), weight(w) {}
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;
};

// The two pools of the world are compiled once, in src/pool_instances.cpp.
extern template class Pool<Entity>;
extern template class Pool<Link>;

// Named entities and weighted links between them.
//
//   W1  connect(a, b) returns the null handle and adds nothing when a or b is
//       not alive, and when a and b are the same entity.
//   W2  Two entities share at most one link, whichever way round it was
//       made. connect on a pair that is already linked adds nothing, leaves
//       the weight as it was, and returns the handle of the link that exists.
//   W3  Removing an entity removes every link it is an end of. The handles
//       of those links are dead afterwards.
//   W4  neighbours(entity) lists the names of the entities linked to it in
//       alphabetical order. It throws StaleHandle for a dead entity.
//   W5  dump() writes one line per entity, "<name>(<level>)", in slot order,
//       and after them one line per link, "<from name>-<to name>:<weight>",
//       in slot order, with the ends the way round they were given to the
//       connect call that made the link.
class World {
public:
    Handle add(const std::string& name, int level = 0);
    bool remove(Handle entity);
    bool has(Handle entity) const { return entities_.alive(entity); }
    const Entity& entity(Handle entity) const { return entities_.get(entity); }

    Handle connect(Handle a, Handle b, int weight = 1);
    bool disconnect(Handle link) { return links_.remove(link); }
    bool linked(Handle link) const { return links_.alive(link); }

    // The weight of the link between a and b, or 0 when they share none.
    int weight_between(Handle a, Handle b) const;

    std::size_t entity_count() const { return entities_.size(); }
    std::size_t link_count() const { return links_.size(); }

    std::vector<std::string> neighbours(Handle entity) const;
    std::string dump() const;

private:
    Pool<Entity> entities_;
    Pool<Link> links_;
};
