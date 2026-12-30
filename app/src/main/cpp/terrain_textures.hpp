#pragma once
#include "voxel_world.hpp"
#include <cstdint>
#include <vector>
#include <array>
namespace ovirix {
constexpr int terrain_texture_size=32,terrain_texture_bases=18,terrain_texture_variants=3;
constexpr int terrain_texture_layers=terrain_texture_bases*terrain_texture_variants;
int terrain_texture(BlockId id,int face,int variant=0);
std::vector<std::uint8_t> terrain_texture_pixels();
std::array<float,3> terrain_average_color(BlockId id,int face=2);
}
