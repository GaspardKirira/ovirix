#pragma once
#include "voxel_world.hpp"
#include <vector>

namespace ovirix {
struct VoxelVertex { float x,y,z,u,v,layer,shade; };
struct ChunkMesh {
    std::vector<VoxelVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::uint32_t solid_blocks=0;
    std::uint32_t faces() const { return static_cast<std::uint32_t>(indices.size()/6); }
};
ChunkMesh mesh_chunk(const World& world,ChunkPos pos);
} // namespace ovirix
