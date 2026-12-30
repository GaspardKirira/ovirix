#pragma once
#include "chunk_mesh.hpp"
#include "world_generator.hpp"
#include <set>
#include <vector>
#include <optional>
namespace ovirix {
struct LodKey {
    int x=0,z=0,level=0;
    auto operator<=>(const LodKey&) const=default;
    int size() const {return 16*(1<<level);}
};
struct LodPlan {
    static constexpr std::size_t max_nodes=4096;
    std::vector<LodKey> roots;
    std::set<LodKey> nodes;
    std::set<LodKey> branches;
    explicit LodPlan(Vec3 player);
};
ChunkMesh terrain_lod_mesh(const WorldGenerator&,LodKey);
double lod_distance(LodKey,Vec3);
struct LodWork {std::optional<LodKey> next;std::size_t pending=0;};
template<class Ready> LodWork select_lod_work(const LodPlan& plan,Vec3 eye,Ready ready){
    LodWork work;double priority=1e30;
    for(auto key:plan.nodes){
        if(ready(key))continue;
        ++work.pending;
        if(key.level<8&&!ready({floor_div(key.x,2),floor_div(key.z,2),key.level+1}))continue;
        // Finish the parent's sibling family before descending further. A
        // child hidden by an incomplete ancestor cannot improve the picture.
        if(key.level<7){
            int gx=floor_div(floor_div(key.x,2),2),gz=floor_div(floor_div(key.z,2),2);bool visible=true;
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)visible=visible&&ready({gx*2+x,gz*2+z,key.level+1});
            if(!visible)continue;
        }
        double score=key.level==8?-1e8+lod_distance(key,eye):lod_distance(key,eye)+key.size()*.01;
        if(score<priority){priority=score;work.next=key;}
    }
    return work;
}
template<class Ready> std::optional<LodKey> lod_cover_at(const LodPlan& plan,Vec3 point,Ready ready){
    LodKey key{floor_div(int(std::floor(point.x)),4096),floor_div(int(std::floor(point.z)),4096),8};
    if(!ready(key))return {};
    while(plan.branches.contains(key)){
        bool complete=true;for(int z=0;z<2;++z)for(int x=0;x<2;++x)complete=complete&&ready({key.x*2+x,key.z*2+z,key.level-1});
        if(!complete)break;
        int size=key.size()/2;key={floor_div(int(std::floor(point.x)),size),floor_div(int(std::floor(point.z)),size),key.level-1};
    }
    return key;
}
} // namespace ovirix
