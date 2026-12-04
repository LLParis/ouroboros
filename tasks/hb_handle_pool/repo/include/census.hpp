#pragma once
#include <string>
#include <vector>

#include "world.hpp"

// Questions about a world, answered through its public interface.

// The number of links that end at `entity`. 0 for an entity that is not alive.
int degree(const World& world, Handle entity);

// Among the listed entities that are alive, the name of the one with the most
// links. Of several with equally many, the alphabetically first name. Empty
// when none of them is alive.
std::string busiest(const World& world, const std::vector<Handle>& entities);

// The sum of the weights of the links between each entity of the path and the
// next. -1 when two neighbours on the path share no link.
int path_weight(const World& world, const std::vector<Handle>& path);
