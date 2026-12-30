#include "terrain_volume.hpp"
#include <chrono>
#include <cmath>
#include <sys/resource.h>
namespace ovirix {
BlockPos TerrainVolume::origin_for(Vec3 p){
    auto snapped=[](double v){return floor_div(int(std::floor(v)),64)*64+32-extent/2;};
    return {snapped(p.x),snapped(p.y),snapped(p.z)};
}
std::unique_ptr<TerrainVolume> generate_terrain_volume(const WorldGenerator& g,BlockPos o,
                                                     const std::atomic<bool>& cancel){
    auto start=std::chrono::steady_clock::now();
    auto v=std::make_unique<TerrainVolume>();v->origin=o;
    v->blocks.resize(TerrainVolume::size*TerrainVolume::size*TerrainVolume::size);
    v->heights.resize(TerrainVolume::size*TerrainVolume::size);
    for(int z=0;z<TerrainVolume::size;++z)for(int x=0;x<TerrainVolume::size;++x){
        if(cancel.load(std::memory_order_relaxed))return {};
        const int wx=o.x+x*TerrainVolume::step+TerrainVolume::step/2;
        const int wz=o.z+z*TerrainVolume::step+TerrainVolume::step/2;
        auto c=g.column(wx,wz);v->heights[z*TerrainVolume::size+x]=c.height;
        for(int y=0;y<TerrainVolume::size;++y){
            BlockPos p{wx,o.y+y*TerrainVolume::step+TerrainVolume::step/2,wz};
            v->blocks[(z*TerrainVolume::size+y)*TerrainVolume::size+x]=std::uint8_t(g.sample_terrain(p,c));
        }
    }
    v->generation_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return v;
}
TerrainVolumeWorker::TerrainVolumeWorker(std::uint64_t seed,unsigned algorithm)
    :generator_(seed,algorithm),thread_(&TerrainVolumeWorker::run,this){}
TerrainVolumeWorker::~TerrainVolumeWorker(){
    {std::lock_guard lock(mutex_);stopping_=true;cancel_=true;}
    wake_.notify_one();thread_.join();
}
void TerrainVolumeWorker::request(BlockPos origin){
    {std::lock_guard lock(mutex_);
        if(desired_&&*desired_==origin)return;
        desired_=origin;++revision_;pending_=true;cancel_=true;
    }
    wake_.notify_one();
}
void TerrainVolumeWorker::pause(){
    std::lock_guard lock(mutex_);if(!desired_&&!pending_)return;
    desired_.reset();++revision_;pending_=false;cancel_=true;
}
std::shared_ptr<const TerrainVolume> TerrainVolumeWorker::ready(){
    std::lock_guard lock(mutex_);return completed_;
}
bool TerrainVolumeWorker::failed(){std::lock_guard lock(mutex_);return failed_;}
void TerrainVolumeWorker::run(){
    // Linux/Android apply pid=0 to this worker, never another process/thread.
    (void)setpriority(PRIO_PROCESS,0,10);
    for(;;){
        std::unique_lock lock(mutex_);wake_.wait(lock,[&]{return stopping_||pending_;});
        if(stopping_)return;
        const auto origin=*desired_;const auto revision=revision_;pending_=false;cancel_=false;
        lock.unlock();
        std::unique_ptr<TerrainVolume> volume;
        try {volume=generate_terrain_volume(generator_,origin,cancel_);}
        catch(...){lock.lock();failed_=true;return;}
        lock.lock();
        if(volume&&!stopping_&&revision==revision_)completed_=std::move(volume);
    }
}
}
