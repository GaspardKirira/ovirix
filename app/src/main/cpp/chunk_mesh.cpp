#include "chunk_mesh.hpp"

namespace ovirix {
namespace {
constexpr int normals[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
// Counter-clockwise viewed from outside each face, tested by CPU cross products.
constexpr float corners[6][4][3]={
    {{1,0,1},{1,0,0},{1,1,0},{1,1,1}},
    {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
    {{0,1,1},{1,1,1},{1,1,0},{0,1,0}},
    {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
    {{0,0,1},{1,0,1},{1,1,1},{0,1,1}},
    {{1,0,0},{0,0,0},{0,1,0},{1,1,0}},
};
float texture(BlockId id,int face) {
    if(id==BlockId::leaves)return 6;
    if(id==BlockId::grass) return face==2?0:face==3?1:5;
    if(id==BlockId::dirt) return 1;
    if(id==BlockId::stone) return 2;
    return face==2||face==3?4:3;
}
}
ChunkMesh mesh_chunk(const World& world,ChunkPos pos) {
    ChunkMesh mesh;auto it=world.chunks.find(pos);if(it==world.chunks.end())return mesh;
    const auto o=origin(pos);
    constexpr float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
    constexpr float shade[6]={0.78F,0.68F,1,0.45F,0.86F,0.72F};
    for(int y=0;y<chunk_size;++y)for(int z=0;z<chunk_size;++z)for(int x=0;x<chunk_size;++x) {
        const auto id=it->second.at(x,y,z);if(!material(id).opaque)continue;
        ++mesh.solid_blocks;
        for(int f=0;f<6;++f) {
            BlockPos next{o.x+x+normals[f][0],o.y+y+normals[f][1],o.z+z+normals[f][2]};
            if(material(world.block(next)).opaque)continue;
            auto base=static_cast<std::uint32_t>(mesh.vertices.size());
            for(int i=0;i<4;++i) mesh.vertices.push_back({x+corners[f][i][0],y+corners[f][i][1],z+corners[f][i][2],uv[i][0],uv[i][1],texture(id,f),shade[f]});
            for(auto i:{0U,1U,2U,0U,2U,3U})mesh.indices.push_back(base+i);
        }
    }
    return mesh;
}
} // namespace ovirix
