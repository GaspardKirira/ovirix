#include "voxel_world.hpp"
#include "world_generator.hpp"
#include <cmath>

namespace ovirix {
std::uint64_t world_fingerprint(const World& w){
    std::uint64_t n=1469598103934665603ULL;
    auto byte=[&](std::uint8_t b){n^=b;n*=1099511628211ULL;};
    for(const auto& [p,c]:w.chunks){for(int coord:{p.x,p.y,p.z}){auto u=static_cast<std::uint32_t>(coord);for(int i=0;i<4;++i)byte(static_cast<std::uint8_t>(u>>(i*8)));}for(auto id:c.blocks)byte(static_cast<std::uint8_t>(id));}
    return n;
}
BlockId World::block(BlockPos p) const {
    auto it=chunks.find(chunk_of(p));
    return it==chunks.end()?(generator?generator->sample(p):BlockId::air):it->second.at(local_coord(p.x),local_coord(p.y),local_coord(p.z));
}
void World::set(BlockPos p,BlockId id) {
    chunks[chunk_of(p)].at(local_coord(p.x),local_coord(p.y),local_coord(p.z))=id;
}
World make_static_world() {
    World w;
    for(int z=-16;z<32;++z) for(int x=-16;x<32;++x) {
        int h=4+(x>7?2:0)+(z>10?1:0);
        for(int y=0;y<=h;++y) w.set({x,y,z},y==h?BlockId::grass:y>=h-2?BlockId::dirt:BlockId::stone);
    }
    // Original test scene: wood posts, a stone wall and steps, all crossing chunk seams.
    for(int z=-5;z<20;z+=8) for(int y=5;y<11;++y) w.set({2,y,z},BlockId::wood);
    for(int x=10;x<19;++x) for(int y=7;y<10;++y) w.set({x,y,4},BlockId::stone);
    for(int i=0;i<4;++i) for(int y=5;y<6+i;++y) w.set({-5+i,y,2},BlockId::wood);
    return w;
}
} // namespace ovirix
