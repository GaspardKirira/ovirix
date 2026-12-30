#include "world_stream.hpp"
#include "terrain_lod.hpp"
#include "terrain_textures.hpp"
#include "player.hpp"
#include "terrain_visibility.hpp"
#include "terrain_volume.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <bit>
#include <cstring>
#include <chrono>
using namespace ovirix;
int main(){
    {
        WorldGenerator generator(999);std::atomic<bool> cancel=false;
        const auto origin=TerrainVolume::origin_for({2240.5,357.62,-639.5});
        auto v=generate_terrain_volume(generator,origin,cancel);
        assert(v&&v->blocks.size()==96*96*96&&v->heights.size()==96*96);
        for(int z=0;z<96;z+=7)for(int x=0;x<96;x+=7)for(int y=0;y<96;y+=7){
            BlockPos p{origin.x+4*x+2,origin.y+4*y+2,origin.z+4*z+2};
            assert(v->at(x,y,z)==generator.sample(p));
            assert(v->heights[z*96+x]==generator.height(p.x,p.z));
        }
        auto repeat=generate_terrain_volume(WorldGenerator(999),origin,cancel);
        assert(repeat->blocks==v->blocks&&repeat->heights==v->heights);
        cancel=true;assert(!generate_terrain_volume(generator,origin,cancel));
        assert(TerrainVolume::origin_for({-.01,-.01,-.01})==BlockPos(-224,-224,-224));
        std::cout<<"PASS cavern volume: 96^3 centre samples, deterministic, negative coordinates, cancellation; generation_ms="<<v->generation_ms<<'\n';
        TerrainVolumeWorker worker(999,WorldGenerator::version);
        auto wait=[&](BlockPos target){
            const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(15);
            for(;;){
                assert(!worker.failed());auto ready=worker.ready();
                if(ready&&ready->origin==target)return ready;
                assert(std::chrono::steady_clock::now()<end);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        };
        const BlockPos alternate{origin.x+64,origin.y,origin.z};
        worker.request(origin);worker.request(alternate);worker.request(origin);
        auto async=wait(origin);assert(async->blocks==v->blocks);
        worker.pause();worker.request(alternate);auto adjacent=wait(alternate);
        for(int z=0;z<96;++z)for(int y=0;y<96;++y)for(int x=0;x<80;++x)
            assert(adjacent->at(x,y,z)==v->at(x+16,y,z));
        worker.request(origin);worker.pause();worker.request(alternate);
        assert(wait(alternate)->blocks==adjacent->blocks);
        std::cout<<"PASS cavern worker: replacements, pause/resume, obsolete publication checks, identical overlapping volume samples\n";
    }
    std::set<BlockId> surfaces;
    for(auto seed:{424242ULL,999ULL,20261229ULL}){
        WorldGenerator g(seed);int low=2000,high=0;std::uint64_t survey=1469598103934665603ULL;
        for(int z=-8192;z<=8192;z+=128)for(int x=-8192;x<=8192;x+=128){auto c=g.column(x,z);low=std::min(low,c.height);high=std::max(high,c.height);surfaces.insert(c.surface);
            for(unsigned value:{unsigned(c.height),unsigned(c.surface),unsigned(c.rock),unsigned(c.strata_offset+64)}){survey^=value;survey*=1099511628211ULL;}
        }
        assert(low<=68&&high>=700&&high<WorldGenerator::world_height);
        auto spawn=g.safe_spawn();WorldStream stream(seed,2);stream.bootstrap(spawn);auto bootstrap=world_fingerprint(stream.world);Player player;player.position=spawn;
        assert(!player.overlaps(stream.world,spawn));assert(material(g.sample({int(std::floor(spawn.x)),int(std::floor(spawn.y))-1,int(std::floor(spawn.z))})).solid);
        for(Vec3 p:{spawn,Vec3{-120,spawn.y+90,90},Vec3{100,800,-160}}){
            for(std::size_t i=0;i<stream.limit+1;++i){auto before=stream.generated;stream.update(p);assert(stream.generated-before<=1);assert(stream.world.chunks.size()<=stream.limit);assert(stream.pending()<=stream.limit);}
        }
        for(auto [x,z]:{std::pair{-17,31},std::pair{1234,-5678},std::pair{0,0}}){
            int y=floor_div(g.height(x,z));ChunkPos p{floor_div(x),y,floor_div(z)};auto chunk=g.generate(p);auto originBlock=origin(p);
            for(int cy=0;cy<16;cy+=3)for(int cz=0;cz<16;cz+=3)for(int cx=0;cx<16;cx+=3)assert(chunk.at(cx,cy,cz)==g.sample({originBlock.x+cx,originBlock.y+cy,originBlock.z+cz}));
            g.generate({p.x+1,p.y,p.z});assert(g.generate(p).blocks==chunk.blocks);
        }
        std::cout<<"seed="<<seed<<" min="<<low<<" max="<<high<<" survey="<<survey<<" bootstrap="<<bootstrap<<" safe_spawn="<<spawn.x<<","<<spawn.y<<","<<spawn.z<<" bounded vertical streaming and order/sample seams PASS\n";
    }
    for(BlockId id:{BlockId::grass,BlockId::humus,BlockId::clay,BlockId::sand,BlockId::gravel,BlockId::granite,BlockId::limestone,BlockId::slate,BlockId::basalt,BlockId::snow,BlockId::ice})assert(surfaces.contains(id));
    WorldGenerator g(999);unsigned caves=0;
    for(int z=-512;z<=512;z+=32)for(int x=-512;x<=512;x+=32)for(int depth=24;depth<=240;depth+=16){int y=g.height(x,z)-depth;if(y>8&&g.sample({x,y,z})==BlockId::air)++caves;}
    assert(caves>50);std::cout<<"deep cave samples="<<caves<<" PASS\n";
    for(auto seed:{999ULL,424242ULL,20261229ULL}){
        WorldGenerator old(seed,2),current(seed,3);
        for(auto p:{ChunkPos{0,7,0},ChunkPos{12,10,-1},ChunkPos{-36,11,-52},ChunkPos{140,22,-40}}){
            auto a=old.generate(p),b=current.generate(p);
            for(std::size_t i=0;i<a.blocks.size();++i){
                assert(material(a.blocks[i]).solid==material(b.blocks[i]).solid);
                assert((a.blocks[i]==BlockId::wood)==(b.blocks[i]==BlockId::wood));
                assert((a.blocks[i]==BlockId::leaves)==(b.blocks[i]==BlockId::leaves));
            }
        }
    }
    std::cout<<"PASS v2/v3 terrain solidity, caves and existing tree identity preserved; exposed-soil refinement only\n";
    for(int distance:{1,3}){
        WorldStream stream(999,distance);auto spawn=stream.generator.safe_spawn();stream.bootstrap(spawn);
        auto settle=[&](Vec3 p){for(std::size_t i=0;i<stream.limit+5;++i){auto generated=stream.generated;stream.update(p);assert(stream.generated-generated<=1&&stream.world.chunks.size()<=stream.limit&&stream.pending()<=stream.limit);}};
        settle(spawn);auto fingerprint=world_fingerprint(stream.world);
        settle({4096.5,800.01,-4096.5});settle({-8192.5,356.01,2048.5});settle(spawn);
        assert(world_fingerprint(stream.world)==fingerprint&&stream.unloaded>0);
        std::cout<<"PASS natural stream distance="<<distance<<" limit="<<stream.limit<<" positive/negative/high-altitude eviction and exact return fingerprint\n";
    }
    {
        WorldStream stream(999,2);auto spawn=stream.generator.safe_spawn();stream.bootstrap(spawn);
        ChunkPos edge{floor_div(int(std::floor(spawn.x)))+1,floor_div(int(std::floor(spawn.y))),floor_div(int(std::floor(spawn.z)))};
        ChunkPos neighbour{edge.x+1,edge.y,edge.z};auto before=mesh_chunk(stream.world,edge);assert(!before.vertices.empty());
        auto revision=stream.world.revisions.at(edge);
        auto equal=[](const ChunkMesh& a,const ChunkMesh& b){assert(a.indices==b.indices&&a.translucent==b.translucent&&a.vertices.size()==b.vertices.size());assert(std::memcmp(a.vertices.data(),b.vertices.data(),a.vertices.size()*sizeof(VoxelVertex))==0);};
        for(std::size_t n=0;n<stream.limit&&!stream.world.chunks.contains(neighbour);++n)stream.update(spawn);
        assert(stream.world.chunks.contains(neighbour));equal(before,mesh_chunk(stream.world,edge));assert(stream.world.revisions.at(edge)==revision);
        stream.update(spawn+Vec3{-16,0,0});assert(!stream.world.chunks.contains(neighbour));
        equal(before,mesh_chunk(stream.world,edge));assert(stream.world.revisions.at(edge)==revision);
        std::cout<<"PASS exact boundary geometry/AO unchanged across neighbour load and eviction; redundant transfers avoided\n";
    }
    for(std::uint64_t seed:{0ULL,18446744073709551615ULL,1234567890123456789ULL,569098877928066776ULL}){
        WorldGenerator randomWorld(seed);auto spawn=randomWorld.safe_spawn();WorldStream stream(seed,2);stream.bootstrap(spawn);
        Player player;player.position=spawn;assert(!player.overlaps(stream.world,spawn));
        for(int frame=0;frame<30;++frame){stream.update(player.position);player.advance(stream.world,{},1.0/60);}
        assert(player.grounded&&!player.overlaps(stream.world,player.position));
        std::cout<<"PASS safe spawn and grounded settle, seed="<<seed<<" position="<<spawn.x<<","<<spawn.y<<","<<spawn.z<<'\n';
    }
    for(int distance:{1,2,3}){
        WorldStream stream(999,distance);const auto spawn=stream.generator.safe_spawn();
        stream.bootstrap(spawn);
        for(int i=0;i<450;++i)stream.update(spawn);
        const auto before=world_fingerprint(stream.world);
        const Vec3 cave{2240.5,356.01,-639.5};
        for(int i=0;i<860;++i){auto previous=stream.generated;stream.update(cave);
            assert(stream.generated-previous<=1&&stream.world.chunks.size()<=stream.limit&&stream.pending()<=stream.limit);}
        assert(stream.underground()&&stream.limit==std::size_t((2*(distance+2)+1)*(2*(distance+2)+1)*7));
        for(BlockPos wall: {BlockPos{2222,383,-677},BlockPos{2204,386,-680},BlockPos{2238,379,-677},BlockPos{2238,365,-679},BlockPos{2284,369,-680},BlockPos{2240,361,-675}}){
            assert(stream.world.chunks.contains(chunk_of(wall)));
            assert(material(stream.world.block(wall)).opaque);
        }
        for(int i=0;i<450;++i)stream.update(spawn);
        assert(!stream.underground()&&world_fingerprint(stream.world)==before);
        std::cout<<"PASS deep cavern distance="<<distance<<": bounded exact roof/walls at35..61m, surface cache restored after exit\n";
    }
    for(Vec3 p:{Vec3{.5,120,.5},Vec3{4095,800,-1},Vec3{-1000000.5,200,1000000.5}}){
        LodPlan plan(p);assert(plan.roots.size()==25&&plan.nodes.size()<=LodPlan::max_nodes);
        for(auto k:plan.branches)for(int z=0;z<2;++z)for(int x=0;x<2;++x)assert(plan.nodes.contains({k.x*2+x,k.z*2+z,k.level-1}));
        std::cout<<"LOD plan position="<<p.x<<","<<p.z<<" nodes="<<plan.nodes.size()<<" bound="<<LodPlan::max_nodes<<" PASS\n";
        std::set<LodKey> ready;int detailed=-1;
        for(int frame=0;frame<200;++frame){
            auto cached=[&](LodKey key){return ready.contains(key);};auto work=select_lod_work(plan,p,cached);
            assert(work.pending==plan.nodes.size()-ready.size()&&work.next);ready.insert(*work.next);
            auto cover=lod_cover_at(plan,p,cached);if(cover&&cover->level==0){detailed=frame+1;break;}
        }
        assert(detailed>0&&detailed<=200);std::cout<<"PASS usable near LOD cover after "<<detailed<<" progressive uploads; no hidden-child starvation\n";
    }
    for(LodKey key: {LodKey{-1,-1,0},LodKey{0,0,1},LodKey{-1,1,4},LodKey{0,0,8}}){auto m=terrain_lod_mesh(g,key);assert(!m.vertices.empty()&&!m.indices.empty());
        for(auto i:m.indices)assert(i<m.vertices.size());for(const auto& v:m.vertices)assert(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&v.layer>=0&&v.layer<terrain_texture_layers);
        for(const auto& v:m.vertices){auto rgb=std::bit_cast<std::uint32_t>(v.shade);assert((rgb&255)>=40&&((rgb>>8)&255)>=40&&((rgb>>16)&255)>=25&&(rgb>>24)==0);assert(v.terrain_light>=54);}
        std::uint64_t meshHash=1469598103934665603ULL;
        for(const auto& v:m.vertices)for(auto byte:std::bit_cast<std::array<std::uint8_t,32>>(v)){meshHash^=byte;meshHash*=1099511628211ULL;}
        std::cout<<"LOD fingerprint key="<<key.x<<","<<key.z<<","<<key.level<<" value="<<meshHash<<"\n";
        for(std::size_t i=0;i<m.indices.size();i+=3){
            auto a=m.vertices[m.indices[i]],b=m.vertices[m.indices[i+1]],c=m.vertices[m.indices[i+2]];
            if(a.ny==0&&b.ny==0&&c.ny==0){
                Vec3 normal{double(a.nx),0,double(a.nz)};
                auto winding=cross(Vec3{b.x-a.x,b.y-a.y,b.z-a.z},Vec3{c.x-a.x,c.y-a.y,c.z-a.z});
                assert(dot(winding,normal)>0); // Every skirt survives outward back-face culling.
            }
        }
        auto repeat=terrain_lod_mesh(g,key);assert(repeat.indices==m.indices&&repeat.vertices.size()==m.vertices.size());
    }
    // Regression for the blue pinholes observed in the canyon wall on Mali.
    // Fine LOD faces use a conforming metre lattice, including steep walls.
    for(LodKey key:{LodKey{41,-27,0},LodKey{20,-14,1}}){
        auto mesh=terrain_lod_mesh(g,key);unsigned walls=0;
        for(std::size_t i=0;i<mesh.indices.size();i+=3){
            const auto& a=mesh.vertices[mesh.indices[i]];
            const auto& b=mesh.vertices[mesh.indices[i+1]];
            const auto& c=mesh.vertices[mesh.indices[i+2]];
            if(a.ny==0)++walls;
            for(auto pair:{std::pair{&a,&b},std::pair{&b,&c},std::pair{&c,&a}}){
                assert(std::abs(pair.first->x-pair.second->x)<=1);
                assert(std::abs(pair.first->y-pair.second->y)<=1);
                assert(std::abs(pair.first->z-pair.second->z)<=1);
            }
        }
        assert(walls>100);
    }
    std::cout<<"PASS canyon fine LOD: conforming metre edges on steep walls, no merged vertical T-junctions\n";
    TerrainVisibility visibility(0);
    assert(visibility.visible({-80,100,-256},{80,150,-128}));
    assert(!visibility.visible({-20,-20,-1200},{20,0,-1000}));
    assert(visibility.visible({-20,600,-1200},{20,800,-1000}));
    assert(visibility.visible({700,-20,-1200},{800,0,-1000}));
    std::cout<<"PASS conservative terrain horizon: hidden low tile rejected; distant summit and lateral view retained\n";
    for(int level=2;level<=8;++level){
        for(int tile:{-2,0}){
            auto west=terrain_lod_mesh(g,{tile,-1,level}),east=terrain_lod_mesh(g,{tile+1,-1,level});
            auto north=terrain_lod_mesh(g,{tile,0,level});
            for(int i=0;i<=32;++i){
                const auto& a=west.vertices[i*33+32];const auto& b=east.vertices[i*33];
                const auto& c=west.vertices[32*33+i];const auto& d=north.vertices[i];
                assert(a.y==b.y&&a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz);
                assert(c.y==d.y&&c.nx==d.nx&&c.ny==d.ny&&c.nz==d.nz);
                assert(std::bit_cast<std::uint32_t>(a.shade)==std::bit_cast<std::uint32_t>(b.shade));
                assert(std::bit_cast<std::uint32_t>(c.shade)==std::bit_cast<std::uint32_t>(d.shade));
            }
        }
    }
    std::cout<<"PASS LOD shared edge heights and packed normals, east/west and north/south, levels2..8, negative/positive tiles; outward skirt winding\n";
    auto pixels=terrain_texture_pixels();assert(pixels.size()==32*32*terrain_texture_layers*4);assert(pixels==terrain_texture_pixels());
    std::uint64_t imageHash=1469598103934665603ULL;for(auto byte:pixels){imageHash^=byte;imageHash*=1099511628211ULL;}
    std::cout<<"Original texture pixel fingerprint="<<imageHash<<" bytes="<<pixels.size()<<'\n';
    std::set<std::uint64_t> fingerprints;for(int layer=0;layer<terrain_texture_layers;++layer){std::uint64_t f=1469598103934665603ULL;for(int i=0;i<32*32*4;++i){f^=pixels[layer*32*32*4+i];f*=1099511628211ULL;}fingerprints.insert(f);}assert(fingerprints.size()==terrain_texture_layers);
    World precision;constexpr int bx=1000000,bz=-1000000;
    for(int z=bz-8;z<=bz+8;++z)for(int x=bx-8;x<=bx+8;++x)for(int y=0;y<=4;++y)precision.set({x,y,z},BlockId::stone);
    Player a,b;a.position=b.position={bx+.5,5.01,bz+.5};InputState input;input.move.y=1;
    for(int i=0;i<20;++i)a.advance(precision,input,1.0/20);for(int i=0;i<120;++i)b.advance(precision,input,1.0/120);
    assert(std::abs(a.position.z-b.position.z)<1e-6&&std::abs(a.position.z-(bz+.5)+3.2)<.01);
    std::cout<<"PASS phase6 CPU: terrain diversity, 54 original 32px textures, LOD budgets, million-metre position precision, legacy-independent physics\n";
}
