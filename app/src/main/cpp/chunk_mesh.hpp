#pragma once
#include "voxel_world.hpp"
#include <vector>
#include <algorithm>

namespace ovirix {
struct VoxelVertex {
    // shade is AO for exact voxels; far terrain reuses its four bytes as
    // prefiltered RGB, read by a separate normalized-byte vertex attribute.
    // The fourth packed byte stores the LOD heightfield sunlight factor.
    float x,y,z,u,v,layer,shade;
    std::int8_t nx,ny,nz,terrain_light;
    VoxelVertex(float px,float py,float pz,float tu,float tv,float tile,float light,float a=0,float b=1,float c=0,float landscapeLight=0):x(px),y(py),z(pz),u(tu),v(tv),layer(tile),shade(light),nx(pack(a)),ny(pack(b)),nz(pack(c)),terrain_light(pack(landscapeLight)){}
    static std::int8_t pack(float v){return static_cast<std::int8_t>(std::clamp(int(v*127+(v>=0?.5F:-.5F)),-127,127));}
};
static_assert(sizeof(VoxelVertex)==32);
struct ChunkMesh {
    std::vector<VoxelVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> translucent;
    float surface_low=0,surface_high=1536;
    std::uint32_t solid_blocks=0;
    std::uint32_t faces() const { return static_cast<std::uint32_t>((indices.size()+translucent.size())/6); }
};
ChunkMesh mesh_chunk(const World& world,ChunkPos pos);
} // namespace ovirix
