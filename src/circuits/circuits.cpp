#include "circuits/circuits.hpp"

#include <stdexcept>

namespace ls::circuits {

const std::vector<Level>& levels() {
    static const std::vector<Level> all = [] {
        std::vector<Level> v{meadow_speedway(), desert_canyon(), neon_city(), sunshine_circuit(), cowbell_meadows(), harbour_town(), aqua_park(), dune_raceway(), frost_peak(), volcano_rim(), palm_beach(), jungle_ruins(), skyline_night(), midnight_docks(), starlight_summit(), rainbow_road()};
        for (size_t i = 0; i < v.size(); ++i)
            if (v[i].index != int(i)) throw std::logic_error("circuit index must match its position");
        return v;
    }();
    return all;
}

const Level& random_level(std::mt19937_64& rng, const Level* current) {
    const auto& all = levels();
    std::vector<const Level*> pool;
    for (const Level& lv : all)
        if (&lv != current) pool.push_back(&lv);
    if (pool.empty()) pool.push_back(&all[0]);
    return *pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng)];
}

}  // namespace ls::circuits
