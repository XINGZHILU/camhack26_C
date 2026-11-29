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
Level sunshine_circuit();
Level cowbell_meadows();
Level harbour_town();
Level aqua_park();
Level dune_raceway();
Level frost_peak();
Level volcano_rim();
Level palm_beach();
Level jungle_ruins();
Level skyline_night();
Level midnight_docks();
Level starlight_summit();
Level rainbow_road();

const std::vector<Level>& levels();

// A Grand Prix: four levels raced in order.
struct Cup {
    std::string name;
    std::array<int, 4> levels;
};
const std::vector<Cup>& cups();
// A random level for the next round; never the same one twice in a row.
const Level& random_level(std::mt19937_64& rng, const Level* current = nullptr);

}  // namespace ls::circuits
