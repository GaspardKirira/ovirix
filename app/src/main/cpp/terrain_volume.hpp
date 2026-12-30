#pragma once
#include "world_generator.hpp"
#include <atomic>
#include <memory>
#include <vector>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>
namespace ovirix {
// CPU representation only. Each four-metre cell samples the same immutable
// terrain at its centre. The exact voxel meshes retain collisions and details.
struct TerrainVolume {
    static constexpr int size=96,step=4,extent=size*step;
    BlockPos origin;
    std::vector<std::uint8_t> blocks;
    std::vector<std::uint16_t> heights;
    double generation_ms=0;
    static BlockPos origin_for(Vec3);
    BlockId at(int x,int y,int z) const {return BlockId(blocks[(z*size+y)*size+x]);}
};
// Cancellation is checked every column, bounding worker shutdown latency.
std::unique_ptr<TerrainVolume> generate_terrain_volume(const WorldGenerator&,BlockPos,
                                                       const std::atomic<bool>& cancel);
// One worker, one desired origin, one completed immutable result. No GL calls.
// A replacement cancels the old job; publication checks its revision.
class TerrainVolumeWorker final {
public:
    TerrainVolumeWorker(std::uint64_t seed,unsigned algorithm);
    ~TerrainVolumeWorker();
    TerrainVolumeWorker(const TerrainVolumeWorker&)=delete;
    TerrainVolumeWorker& operator=(const TerrainVolumeWorker&)=delete;
    void request(BlockPos);
    void pause();
    std::shared_ptr<const TerrainVolume> ready();
    bool failed();
private:
    void run();
    WorldGenerator generator_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::atomic<bool> cancel_=false;
    bool stopping_=false,pending_=false,failed_=false;
    std::optional<BlockPos> desired_;
    std::uint64_t revision_=0;
    std::shared_ptr<const TerrainVolume> completed_;
    std::thread thread_;
};
}
