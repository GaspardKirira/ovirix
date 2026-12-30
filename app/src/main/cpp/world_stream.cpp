#include "world_stream.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
namespace ovirix {
WorldStream::WorldStream(std::uint64_t seed,int distance,unsigned algorithm):generator(seed,algorithm),radius(std::clamp(distance,1,3)),limit(static_cast<std::size_t>((2*radius+1)*(2*radius+1)*(algorithm==1?6:9))){if(algorithm>=2)world.generator=&generator;}
void WorldStream::changed(ChunkPos p){
    // In natural worlds the immutable generator supplies the full meshing halo.
    // Loading/evicting an identical neighbour cannot change geometry or AO.
    // Only a newly loaded chunk needs uploading; retain the legacy v1 behavior.
    if(generator.algorithm()>=2){if(world.chunks.contains(p))world.revisions[p]=++revision_;return;}
    for(auto d:std::initializer_list<ChunkPos>{{0,0,0},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}){ChunkPos n{p.x+d.x,p.y+d.y,p.z+d.z};if(world.chunks.contains(n))world.revisions[n]=++revision_;}
}
void WorldStream::load(ChunkPos p){
    if(world.chunks.size()>=limit||world.chunks.contains(p))return;
    auto start=measurements?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};world.chunks.emplace(p,generator.generate(p));changed(p);++generated;
    generation_ms=measurements?std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count():0;
}
void WorldStream::bootstrap(Vec3 position){
    int cx=floor_div(static_cast<int>(std::floor(position.x))),cz=floor_div(static_cast<int>(std::floor(position.z)));
    if(generator.algorithm()>=2){int cy=floor_div(static_cast<int>(std::floor(position.y)));for(int z=cz-1;z<=cz+1;++z)for(int x=cx-1;x<=cx+1;++x)for(int y=cy-1;y<=cy+1;++y)load({x,y,z});return;}
    for(int z=cz-1;z<=cz+1;++z)for(int x=cx-1;x<=cx+1;++x)for(int y=0;y<6;++y)load({x,y,z});
}
void WorldStream::update(Vec3 position){
    ChunkPos now{floor_div(static_cast<int>(std::floor(position.x))),generator.algorithm()==1?0:floor_div(static_cast<int>(std::floor(position.y))),floor_div(static_cast<int>(std::floor(position.z)))};
    bool deep=false;
    if(generator.algorithm()>=2){
        const double cover=generator.height(int(std::floor(position.x)),int(std::floor(position.z)))-position.y;
        deep=cover>(underground_?16:32);
    }
    if(now!=center_||deep!=underground_){
        underground_=deep;
        const int horizontal=radius+(deep?2:0);
        // Surface LOD cannot represent a cavern roof. Load a bounded exact
        // volume in deep terrain instead of spending those slots on distant
        // surface layers hundreds of metres above the player.
        limit=std::size_t((2*horizontal+1)*(2*horizontal+1)*(generator.algorithm()==1?6:deep?7:9));
        center_=now;
        std::vector<ChunkPos> desired;
        for(int z=now.z-horizontal;z<=now.z+horizontal;++z)for(int x=now.x-horizontal;x<=now.x+horizontal;++x){
            if(generator.algorithm()==1){for(int y=0;y<6;++y)desired.push_back({x,y,z});}
            else {
                if(!deep){int surface=floor_div(generator.height(x*16+8,z*16+8));
                    for(int y=surface-2;y<=surface+1;++y)if(y>=0&&y<96)desired.push_back({x,y,z});}
                const int vertical=deep?3:2;
                for(int y=now.y-vertical;y<=now.y+vertical;++y)if(y>=0&&y<96)desired.push_back({x,y,z});
            }
        }
        std::sort(desired.begin(),desired.end());desired.erase(std::unique(desired.begin(),desired.end()),desired.end());
        for(auto it=world.chunks.begin();it!=world.chunks.end();){auto p=it->first;if(!std::binary_search(desired.begin(),desired.end(),p)){it=world.chunks.erase(it);world.revisions.erase(p);changed(p);++unloaded;}else ++it;}
        desired.erase(std::remove_if(desired.begin(),desired.end(),[&](auto p){return world.chunks.contains(p);}),desired.end());
        int cy=floor_div(static_cast<int>(position.y));
        std::sort(desired.begin(),desired.end(),[&](auto a,auto b){auto score=[&](auto p){return 10*((p.x-now.x)*(p.x-now.x)+(p.z-now.z)*(p.z-now.z))+std::abs(p.y-cy);};return score(a)!=score(b)?score(a)<score(b):a<b;});
        pending_.assign(desired.begin(),desired.end());
    }
    if(!pending_.empty()){auto p=pending_.front();pending_.pop_front();load(p);}
}
} // namespace ovirix
