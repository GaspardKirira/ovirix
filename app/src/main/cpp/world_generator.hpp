#pragma once
#include "voxel_world.hpp"
#include "math.hpp"
#include <array>
#include <cstdint>
namespace ovirix {
struct TerrainColumn {
    int height=0,strata_offset=0;
    double slope=0,moisture=0,cold=0;
    BlockId surface=BlockId::grass,rock=BlockId::granite;
};
class WorldGenerator {
public:
    static constexpr std::uint32_t version=3;
    static constexpr int world_height=1536;
    explicit WorldGenerator(std::uint64_t seed,unsigned algorithm=version):seed_(seed),algorithm_(algorithm){}
    std::uint64_t seed() const {return seed_;}
    unsigned algorithm() const {return algorithm_;}
    int height(int x,int z) const;
    TerrainColumn column(int x,int z) const;
    BlockId natural_material(const TerrainColumn&,int y) const;
    // Terrain-only sampling with a precomputed column, for bounded 3D LOD.
    // Trees remain in the exact voxel meshes; this does not change generation.
    BlockId sample_terrain(BlockPos p,const TerrainColumn& c) const {return natural_block(p,c);}
    Chunk generate(ChunkPos) const;
    BlockId sample(BlockPos) const;
    Vec3 safe_spawn() const;
    Vec3 safe_spawn_near(int x,int z) const;
private:
    std::uint64_t seed_;
    unsigned algorithm_;
    struct Cache { int x=0,z=0;bool valid=false;TerrainColumn column; };
    mutable std::array<Cache,2048> columns_{};
    std::uint64_t value(int x,int y,int z,std::uint64_t salt=0) const;
    double noise(double x,double y,double z,std::uint64_t salt) const;
    int natural_height(int x,int z) const;
    BlockId natural_block(BlockPos,const TerrainColumn&) const;
    Chunk generate_natural(ChunkPos) const;
    BlockId terrain(BlockPos,int h) const;
    bool tree(int cx,int cz,int& x,int& z,int& base,int& length) const;
};
} // namespace ovirix
