#include "math.hpp"
#include "chunk_mesh.hpp"
#include "player.hpp"
#include "world_stream.hpp"
#include <cassert>
#include <iostream>
using namespace ovirix;
int main() {
    assert(floor_div(-1)==-1 && floor_div(-16)==-1 && floor_div(-17)==-2);
    assert(local_coord(-1)==15 && local_coord(-16)==0);
    assert(dot(normalized({0,3,0}),Vec3{0,1,0})==1);
    assert(dot(cross({1,0,0},{0,1,0}),Vec3{0,0,1})==1);
    auto view=look_at({0,0,5},{0,0,0});assert(view.v[14]==-5);
    auto matrix=perspective(1,2,0.1F,100);assert(matrix.v[0]>0 && matrix.v[11]==-1);
    auto identity=Mat4::identity()*translation({2,3,4});assert(identity.v[12]==2 && identity.v[13]==3);
    World w;w.set({0,0,0},BlockId::stone);auto cube=mesh_chunk(w,{0,0,0});assert(cube.faces()==6);
    for(int f=0;f<6;++f) {
        auto a=cube.vertices[f*4],b=cube.vertices[f*4+1],c=cube.vertices[f*4+2];
        Vec3 normal=cross({b.x-a.x,b.y-a.y,b.z-a.z},{c.x-a.x,c.y-a.y,c.z-a.z});
        Vec3 center{a.x+b.x+c.x-1.5F,a.y+b.y+c.y-1.5F,a.z+b.z+c.z-1.5F};
        assert(dot(normal,center)>0);
    }
    w.set({1,0,0},BlockId::dirt);assert(mesh_chunk(w,{0,0,0}).faces()==10);
    World seam;seam.set({-1,0,0},BlockId::stone);seam.set({0,0,0},BlockId::stone);
    assert(mesh_chunk(seam,{-1,0,0}).faces()+mesh_chunk(seam,{0,0,0}).faces()==10);
    World solid;for(int z=0;z<16;++z)for(int y=0;y<16;++y)for(int x=0;x<32;++x)solid.set({x,y,z},BlockId::stone);
    assert(mesh_chunk(solid,{0,0,0}).faces()+mesh_chunk(solid,{1,0,0}).faces()==2560);
    auto terrain=make_static_world();std::uint32_t faces=0,blocks=0;
    for(const auto& [pos,chunk]:terrain.chunks) { (void)chunk;auto m=mesh_chunk(terrain,pos);faces+=m.faces();blocks+=m.solid_blocks; }
    assert(terrain.chunks.size()==9 && faces<blocks*6);
    std::cout<<"PASS phase3: math, negative coordinates, winding, internal/seam face culling; chunks="<<terrain.chunks.size()<<" blocks="<<blocks<<" faces="<<faces<<" naive="<<blocks*6<<'\n';
    auto course=make_controller_world();Player player;
    for(int i=0;i<60;++i)player.advance(course,{},1.0/60);
    assert(player.grounded&&!player.overlaps(course,player.position));
    InputState forward;forward.move.y=1;
    for(int i=0;i<180;++i)player.advance(course,forward,1.0/60);
    assert(player.position.z>=-2.71F&&player.wall_hits>0);
    auto hit=raycast(course,{.5F,6.62F,1.5F},{0,0,-1});assert(hit&&hit->block.z==-4&&hit->face.z==1);
    player.position={.5F,5.01F,1.5F};player.velocity={};player.reset_clock();
    for(int i=0;i<60;++i)player.advance(course,{},1.0/60);
    InputState jumping;jumping.jump=true;player.advance(course,jumping,1.0/60);double start_y=player.position.y,max_y=start_y;
    for(int i=0;i<120;++i){player.advance(course,{},1.0/60);max_y=std::max(max_y,player.position.y);}
    assert(max_y>6&&player.grounded&&player.jumps==1);
    World drop;
    for(int cy=-1;cy<=2;++cy)for(int cz=-1;cz<=0;++cz)for(int cx=-1;cx<=0;++cx)
        drop.chunks.try_emplace(ChunkPos{cx,cy,cz});
    for(int z=-8;z<8;++z)for(int x=-8;x<8;++x)drop.set({x,0,z},BlockId::stone);
    for(double height:{2.057,12.193,31.273})for(double hz:{20.0,60.0,120.0}){
        Player falling;falling.position={-.5,height,-.5};bool landed=false;
        for(int tick=0;tick<int(hz*5);++tick){
            falling.advance(drop,{},1/hz);
            assert(!falling.overlaps(drop,falling.position));
            if(falling.grounded){assert(std::abs(falling.position.y-1)<.0001);landed=true;}
        }
        assert(landed);
    }
    drop.set({-1,3,-1},BlockId::stone);
    Player ceiling;ceiling.position={-.5,1,-.5};ceiling.grounded=true;
    InputState ceiling_jump;ceiling_jump.jump=true;ceiling.advance(drop,ceiling_jump,1.0/120);
    double highest=ceiling.position.y;
    for(int tick=0;tick<240;++tick){ceiling.advance(drop,{},1.0/120);highest=std::max(highest,ceiling.position.y);assert(!ceiling.overlaps(drop,ceiling.position));}
    assert(std::abs(highest-1.2)<.0001&&ceiling.grounded);
    std::cout<<"PASS vertical contacts: varied high falls at 20/60/120 Hz, exact grounded support, ceiling contact and negative coordinates\n";
    Player a,b;InputState diagonal;diagonal.move={1,1};
    for(int i=0;i<20;++i)a.advance(course,diagonal,1.0/20);
    for(int i=0;i<120;++i)b.advance(course,diagonal,1.0/120);
    assert(std::abs(a.position.x-b.position.x)<.01F&&std::abs(a.position.z-b.position.z)<.01F);
    assert(std::sqrt((a.position.x-.5F)*(a.position.x-.5F)+(a.position.z-1.5F)*(a.position.z-1.5F))<3.21F);
    TouchControls touch;touch.resize(3120,1440);auto layout=control_layout(3120,1440);
    touch.down(7,layout.stick.x,layout.stick.y);touch.move(7,layout.stick.x+100,layout.stick.y-100);
    touch.down(2,2000,500);touch.move(2,2200,600);touch.down(4,layout.jump.x,layout.jump.y);touch.down(9,layout.run.x,layout.run.y);
    auto simultaneous=touch.take();assert(simultaneous.move.x>0&&simultaneous.move.y>0&&simultaneous.look.x>0&&simultaneous.jump&&simultaneous.run);
    touch.up(2);touch.up(7);touch.cancel();assert(touch.take().move.x==0&&!touch.take().run);
    InputState extreme;extreme.look.y=99;player.advance(course,extreme,0);assert(player.pitch<=1.45F);
    std::cout<<"PASS phase4: fixed timestep 20/120 Hz equivalence, wall/diagonal collisions, jump/gravity/landing, ray face, multitouch roles and cancel\n";
    WorldGenerator generator(424242,1),other(999,1);
    std::map<ChunkPos,Chunk> ordered;
    for(int x=-1;x<=1;++x)for(int y=0;y<6;++y)ordered[{x,y,-1}]=generator.generate({x,y,-1});
    unsigned differing=0;
    for(auto it=ordered.rbegin();it!=ordered.rend();++it){auto repeat=generator.generate(it->first);assert(repeat.blocks==it->second.blocks);if(other.generate(it->first).blocks!=repeat.blocks)++differing;
        auto o=origin(it->first);for(int y:{0,7,15})for(int z:{0,15})for(int x:{0,15})assert(repeat.at(x,y,z)==generator.sample({o.x+x,o.y+y,o.z+z}));}
    assert(differing>0);
    unsigned trunks=0,foliage=0,caves=0;
    for(const auto& [pos,chunk]:ordered){(void)pos;for(auto id:chunk.blocks){trunks+=id==BlockId::wood;foliage+=id==BlockId::leaves;}}
    for(int z=-128;z<=128;z+=8)for(int x=-128;x<=128;x+=8)for(int y=8;y<generator.height(x,z)-5;y+=4)if(generator.sample({x,y,z})==BlockId::air)++caves;
    assert(trunks>0&&foliage>0&&caves>0);
    int low=1000,high=0;
    for(int z=-1024;z<=1024;z+=32)for(int x=-1024;x<=1024;x+=32){int h=generator.height(x,z);low=std::min(low,h);high=std::max(high,h);}
    assert(high>=55&&low<=28);
    std::cout<<"Generator features: trunks="<<trunks<<" leaves="<<foliage<<" cave samples="<<caves<<" sampled height range="<<low<<".."<<high<<'\n';
    for(int z=-64;z<64;z+=7)for(int x=-64;x<64;++x)assert(std::abs(generator.height(x,z)-generator.height(x+1,z))<=3);
    WorldStream streaming(424242,1,1);auto spawn=generator.safe_spawn();streaming.bootstrap(spawn);
    std::cout<<"Reference bootstrap seed=424242 chunks="<<streaming.world.chunks.size()<<" fingerprint="<<world_fingerprint(streaming.world)<<'\n';
    Player born;born.position=spawn;assert(!born.overlaps(streaming.world,spawn));assert(material(generator.sample({static_cast<int>(std::floor(spawn.x)),static_cast<int>(std::floor(spawn.y))-1,static_cast<int>(std::floor(spawn.z))})).solid);
    for(int i=0;i<70;++i){auto previous=streaming.generated;streaming.update({-40,spawn.y,33});assert(streaming.generated-previous<=1);assert(streaming.world.chunks.size()<=streaming.limit);}
    assert(streaming.generated>54&&streaming.unloaded>0&&streaming.center().x==-3&&streaming.center().z==2);
    for(int distance=1;distance<=3;++distance){
        WorldStream bounded(424242,distance,1);bounded.bootstrap(spawn);
        assert(bounded.limit==static_cast<std::size_t>((2*distance+1)*(2*distance+1)*6));
        for(Vec3 destination:{Vec3{-80,spawn.y,-97},Vec3{113,spawn.y,81},spawn}){
            for(std::size_t i=0;i<=bounded.limit;++i){
                auto previous=bounded.generated;bounded.update(destination);
                assert(bounded.generated-previous<=1&&bounded.world.chunks.size()<=bounded.limit);
            }
            assert(bounded.world.chunks.size()==bounded.limit);
            for(const auto& [position,chunk]:bounded.world.chunks)
                assert(chunk.blocks==generator.generate(position).blocks);
        }
        assert(bounded.unloaded>0);
    }
    std::cout<<"PASS streaming distances 1/2/3: complete bounded caches, one generation per update, positive/negative travel and identical regeneration after eviction\n";
    assert(aabb_visible(Mat4::identity(),{-.5F,-.5F,-.5F},{.5F,.5F,.5F}));
    assert(!aabb_visible(Mat4::identity(),{2,2,2},{3,3,3}));
    std::uint64_t fingerprint=1469598103934665603ULL;for(const auto& [key,chunk]:ordered){(void)key;for(auto id:chunk.blocks){fingerprint^=static_cast<std::uint8_t>(id);fingerprint*=1099511628211ULL;}}
    std::cout<<"PASS phase5: generator="<<generator.algorithm()<<" seed=424242 fingerprint="<<fingerprint<<" order independence, multiple seeds, sample/seam agreement, negative streaming, safe spawn, resident bound and frustum\n";
}
