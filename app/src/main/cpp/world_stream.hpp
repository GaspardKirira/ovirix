#pragma once
#include "world_generator.hpp"
#include <deque>
#include <limits>
namespace ovirix {
struct WorldStream {
    explicit WorldStream(std::uint64_t seed,int distance=2,unsigned algorithm=WorldGenerator::version);
    WorldGenerator generator;
    World world;
    WorldStream(const WorldStream&)=delete;
    WorldStream& operator=(const WorldStream&)=delete;
    int radius;
    std::size_t limit;
    unsigned generated=0,unloaded=0;
    double generation_ms=0;
    bool measurements=true;
    void bootstrap(Vec3 position);
    void update(Vec3 position);
    std::size_t pending() const {return pending_.size();}
    ChunkPos center() const {return center_;}
    bool underground() const {return underground_;}
private:
    ChunkPos center_{std::numeric_limits<int>::max(),0,0};
    std::deque<ChunkPos> pending_;
    std::uint64_t revision_=0;
    bool underground_=false;
    void changed(ChunkPos);
    void load(ChunkPos);
};
} // namespace ovirix
