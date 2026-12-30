#include "chunk_mesh.hpp"
#include "terrain_textures.hpp"
#include <algorithm>
#include <array>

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

}
ChunkMesh mesh_chunk(const World& world,ChunkPos pos) {
    ChunkMesh mesh;auto it=world.chunks.find(pos);if(it==world.chunks.end())return mesh;
    const auto o=origin(pos);
    constexpr float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
    if(std::all_of(it->second.blocks.begin(),it->second.blocks.end(),[](auto b){return b==BlockId::air;}))return mesh;
    std::array<BlockId,18*18*18> halo{};
    auto at=[&](int x,int y,int z)->BlockId&{return halo[((y+1)*18+z+1)*18+x+1];};
    for(int y=-1;y<=16;++y)for(int z=-1;z<=16;++z)for(int x=-1;x<=16;++x)
        at(x,y,z)=world.block({o.x+x,o.y+y,o.z+z});
    for(int y=0;y<chunk_size;++y)for(int z=0;z<chunk_size;++z)for(int x=0;x<chunk_size;++x) {
        const auto id=it->second.at(x,y,z);if(id==BlockId::air)continue;
        ++mesh.solid_blocks;
        for(int f=0;f<6;++f) {
            BlockPos next{x+normals[f][0],y+normals[f][1],z+normals[f][2]};
            if(material(at(next.x,next.y,next.z)).opaque||at(next.x,next.y,next.z)==id)continue;
            auto base=static_cast<std::uint32_t>(mesh.vertices.size());
            int variant=static_cast<int>((static_cast<unsigned>(o.x+x)*73856093U^static_cast<unsigned>(o.z+z)*19349663U^static_cast<unsigned>(o.y+y)*83492791U)%3);
            for(int i=0;i<4;++i){
                int tangent[2],n=0;for(int axis=0;axis<3;++axis)if(normals[f][axis]==0)tangent[n++]=axis;
                int a[3]={next.x,next.y,next.z},b[3]={next.x,next.y,next.z},c[3]={next.x,next.y,next.z};
                for(int k=0;k<2;++k){int axis=tangent[k],sign=corners[f][i][axis]>.5F?1:-1;(k==0?a:b)[axis]+=sign;c[axis]+=sign;}
                int sa=material(at(a[0],a[1],a[2])).opaque,sb=material(at(b[0],b[1],b[2])).opaque,sc=material(at(c[0],c[1],c[2])).opaque;
                float ao=.70F+.10F*(sa&&sb?0:3-sa-sb-sc);
                mesh.vertices.push_back({x+corners[f][i][0],y+corners[f][i][1],z+corners[f][i][2],uv[i][0],uv[i][1],static_cast<float>(terrain_texture(id,f,variant)),ao,static_cast<float>(normals[f][0]),static_cast<float>(normals[f][1]),static_cast<float>(normals[f][2])});
            }
            for(auto i:{0U,1U,2U,0U,2U,3U})(id==BlockId::ice?mesh.translucent:mesh.indices).push_back(base+i);
        }
    }
    return mesh;
}
} // namespace ovirix
