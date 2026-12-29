#include "world_stream.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
namespace ovirix {
WorldStream::WorldStream(std::uint64_t seed,int distance):generator(seed),radius(std::clamp(distance,1,3)),limit(static_cast<std::size_t>((2*radius+1)*(2*radius+1)*6)){}
void WorldStream::changed(ChunkPos p){
    for(auto d:std::initializer_list<ChunkPos>{{0,0,0},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}){ChunkPos n{p.x+d.x,p.y+d.y,p.z+d.z};if(world.chunks.contains(n))world.revisions[n]=++revision_;}
}
void WorldStream::load(ChunkPos p){
    if(world.chunks.size()>=limit||world.chunks.contains(p))return;
    auto start=measurements?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};world.chunks.emplace(p,generator.generate(p));changed(p);++generated;
    generation_ms=measurements?std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count():0;
}
void WorldStream::bootstrap(Vec3 position){
    int cx=floor_div(static_cast<int>(std::floor(position.x))),cz=floor_div(static_cast<int>(std::floor(position.z)));
    for(int z=cz-1;z<=cz+1;++z)for(int x=cx-1;x<=cx+1;++x)for(int y=0;y<6;++y)load({x,y,z});
}
void WorldStream::update(Vec3 position){
    ChunkPos now{floor_div(static_cast<int>(std::floor(position.x))),0,floor_div(static_cast<int>(std::floor(position.z)))};
    if(now!=center_){
        center_=now;
        for(auto it=world.chunks.begin();it!=world.chunks.end();){auto p=it->first;if(std::abs(p.x-now.x)>radius||std::abs(p.z-now.z)>radius){it=world.chunks.erase(it);world.revisions.erase(p);changed(p);++unloaded;}else ++it;}
        std::vector<ChunkPos> desired;
        for(int z=now.z-radius;z<=now.z+radius;++z)for(int x=now.x-radius;x<=now.x+radius;++x)for(int y=0;y<6;++y)if(!world.chunks.contains({x,y,z}))desired.push_back({x,y,z});
        int cy=floor_div(static_cast<int>(position.y));
        std::sort(desired.begin(),desired.end(),[&](auto a,auto b){auto score=[&](auto p){return 10*((p.x-now.x)*(p.x-now.x)+(p.z-now.z)*(p.z-now.z))+std::abs(p.y-cy);};return score(a)!=score(b)?score(a)<score(b):a<b;});
        pending_.assign(desired.begin(),desired.end());
    }
    if(!pending_.empty()){auto p=pending_.front();pending_.pop_front();load(p);}
}
} // namespace ovirix
