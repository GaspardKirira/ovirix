#pragma once
#include "voxel_world.hpp"
#include "math.hpp"
#include <cstdint>
namespace ovirix {
class WorldGenerator {
public:
    static constexpr std::uint32_t version=1;
    static constexpr int world_height=96;
    explicit WorldGenerator(std::uint64_t seed):seed_(seed){}
    std::uint64_t seed() const {return seed_;}
    int height(int x,int z) const;
    Chunk generate(ChunkPos) const;
    BlockId sample(BlockPos) const;
    Vec3 safe_spawn() const;
private:
    std::uint64_t seed_;
    std::uint64_t value(int x,int y,int z,std::uint64_t salt=0) const;
    double noise(double x,double y,double z,std::uint64_t salt) const;
    BlockId terrain(BlockPos,int h) const;
    bool tree(int cx,int cz,int& x,int& z,int& base,int& length) const;
};
} // namespace ovirix
