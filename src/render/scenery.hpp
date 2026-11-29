// Level scenery and body meshes, as plain vertex data (uploaded by render/gl).
#pragma once

#include <optional>
#include <random>
#include <string>
#include <vector>

#include "render/mesh.hpp"
#include "world/sim.hpp"

namespace ls::render {

struct StaticPart {
    MeshBuilder mesh;
    int depth_offset = 0;      // polygon offset, to keep road markings above the road
    double particle_box = 0.0; // > 0: weather particle field (animated in the vertex shader)
    double particle_height = 1.0; // vertical wrap band of that field
    Vec3 air_velocity{};       // weather drift (obj_vel)
};

// All static meshes of the current level: ground, track, barriers, markings, boost pads,
// clocks, beach balls, level decoration, sky and weather.
std::vector<StaticPart> build_static(const World& world);

void decor_meadow(MeshBuilder& mb, const Track& tr, const Theme& theme, std::mt19937_64& rng);
void decor_desert(MeshBuilder& mb, const Track& tr, const Theme& theme, std::mt19937_64& rng);
void decor_city(MeshBuilder& mb, const Track& tr, const Theme& theme, std::mt19937_64& rng);
void decor_space(MeshBuilder& mb, const Track& tr, const Theme& theme, std::mt19937_64& rng);
MeshBuilder sky_mesh(const Theme& theme, std::mt19937_64& rng);
std::optional<StaticPart> weather_part(const Theme& theme, unsigned seed);

MeshBuilder car_mesh(RGB3 body);
MeshBuilder obstacle_mesh(const std::string& kind, const std::string& style, Vec3 size);
MeshBuilder clock_hand_mesh(bool night);
MeshBuilder pickup_mesh();
MeshBuilder photon_mesh();
MeshBuilder flash_mesh();
MeshBuilder shard_mesh();
MeshBuilder shadow_mesh(int rings = 4, int seg = 20);

// Helpers shared by the scenery files.
inline double uniform(std::mt19937_64& rng, double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); }
inline int randint(std::mt19937_64& rng, int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }
inline const RGB3 WHITE{0.95, 0.95, 0.95}, BLACK{0.08, 0.08, 0.08};
std::vector<Vec3> scatter(const Track& tr, std::mt19937_64& rng, int count, double clearance, double spread = 450.0,
                          int tries = 20);

}  // namespace ls::render
