// The circuits, one source file each.  Every round (single player or multiplayer) is raced on
// a randomly chosen one; a level's index is its position in levels() (sent over the network).
#pragma once

#include <random>
#include <vector>

#include "circuits/base.hpp"

namespace ls::circuits {

Level meadow_speedway();
Level desert_canyon();
Level neon_city();

const std::vector<Level>& levels();
// A random level for the next round; never the same one twice in a row.
const Level& random_level(std::mt19937_64& rng, const Level* current = nullptr);

}  // namespace ls::circuits
