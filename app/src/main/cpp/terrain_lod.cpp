#include "terrain_lod.hpp"
#include "terrain_textures.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>
namespace ovirix {
double lod_distance(LodKey k,Vec3 p){
    double s=k.size(),dx=std::max({k.x*s-p.x,0.0,p.x-(k.x+1)*s});
    double dz=std::max({k.z*s-p.z,0.0,p.z-(k.z+1)*s});return std::hypot(dx,dz);
}
LodPlan::LodPlan(Vec3 p){
    auto visit=[&](auto&& self,LodKey k)->void{
        nodes.insert(k);
        // Metre steps remain available to about 128 m; larger cells are used
        // progressively beyond that. Geographic extent and voxel collision
        // distances are unchanged. The previous 208 m fine ring spent most
        // of the thermally constrained mobile GPU budget on distant steps.
        if(k.level>0&&lod_distance(k,p)<k.size()*3.0+32){
            branches.insert(k);
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)self(self,{k.x*2+x,k.z*2+z,k.level-1});
        }
    };
    int cx=floor_div(static_cast<int>(std::floor(p.x)),4096),cz=floor_div(static_cast<int>(std::floor(p.z)),4096);
    for(int z=cz-2;z<=cz+2;++z)for(int x=cx-2;x<=cx+2;++x){LodKey k{x,z,8};roots.push_back(k);visit(visit,k);}
    if(nodes.size()>max_nodes)throw std::runtime_error("LOD plan exceeds deterministic resident budget");
}
ChunkMesh terrain_lod_mesh(const WorldGenerator& g,LodKey k){
    ChunkMesh m;int cells=k.level==0?16:32,step=k.size()/cells,size=k.size(),ox=k.x*size,oz=k.z*size;
    std::array<int,35*35> heights{};auto h=[&](int x,int z)->int&{return heights[(z+1)*35+x+1];};
    std::array<Vec3,35*35> colors{};std::array<BlockId,35*35> surfaces{};
    auto index=[](int x,int z){return (z+1)*35+x+1;};
    for(int z=-1;z<=cells+1;++z)for(int x=-1;x<=cells+1;++x){
        {
            auto c=g.column(ox+x*step,oz+z*step);h(x,z)=c.height+1;surfaces[index(x,z)]=c.surface;
            auto top=terrain_average_color(c.surface);
            auto side=terrain_average_color(g.natural_material(c,c.height-std::min(24,int(c.slope*.5))),0);
            // A steep voxel slope exposes side faces as well as its tops.
            // Include the original side texture/stratum instead of whitening
            // an entire distant cliff with the snow on its horizontal ledges.
            double weight=1/(1+c.slope);
            colors[index(x,z)]={top[0]*weight+side[0]*(1-weight),top[1]*weight+side[1]*(1-weight),top[2]*weight+side[2]*(1-weight)};
        }
    }
    std::array<float,35*35> surfaceLight{};
    const Vec3 sun=normalized({.35,.82,.28});
    for(int z=0;z<=cells;++z)for(int x=0;x<=cells;++x){
        Vec3 n=normalized({double(h(x-1,z)-h(x+1,z)),double(step*2),double(h(x,z-1)-h(x,z+1))});
        surfaceLight[index(x,z)]=float(.43+.57*std::max(0.0,dot(n,sun)));
    }
    auto filteredPayload=[&](int x,int z){
        Vec3 rgb=(colors[index(x,z)]+colors[index(x-1,z)]+colors[index(x+1,z)]+
                  colors[index(x,z-1)]+colors[index(x,z+1)])*.2;
        static_assert(std::endian::native==std::endian::little);
        auto byte=[](double value){return std::uint32_t(std::clamp(int(value*255+.5),0,255));};
        std::uint32_t packed=byte(rgb.x)|(byte(rgb.y)<<8)|(byte(rgb.z)<<16);
        return std::bit_cast<float>(packed);
    };
    auto quad=[&](std::array<Vec3,4> p,BlockId material,int face,Vec3 normal,float repeatX,float repeatY){
        auto base=static_cast<std::uint32_t>(m.vertices.size());
        int variant=static_cast<int>((static_cast<unsigned>(ox+static_cast<int>(p[0].x))*73856093U^static_cast<unsigned>(oz+static_cast<int>(p[0].z))*19349663U)%3);
        constexpr float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
        for(int i=0;i<4;++i)m.vertices.push_back({static_cast<float>(p[i].x),static_cast<float>(p[i].y),static_cast<float>(p[i].z),uv[i][0]*repeatX,uv[i][1]*repeatY,static_cast<float>(terrain_texture(material,face,variant)),filteredPayload(int(p[i].x)/step,int(p[i].z)/step),static_cast<float>(normal.x),static_cast<float>(normal.y),static_cast<float>(normal.z),surfaceLight[index(int(p[i].x)/step,int(p[i].z)/step)]});
        // Match every skirt's winding to its outward normal, so the whole
        // landscape can use back-face culling instead of drawing both sides.
        bool reversed=dot(cross(p[1]-p[0],p[2]-p[0]),normal)<0;
        for(auto i:{0U,1U,2U,0U,2U,3U})m.indices.push_back(base+(reversed?(i==1?3U:i==3?1U:i):i));
    };
    if(step==1)for(int z=0;z<cells;++z)for(int x=0;x<cells;++x){
        double ax=x*step,az=z*step,bx=ax+step,bz=az+step;
        auto profile=g.column(ox+x*step,oz+z*step);
        if(step==1){
            double y=h(x,z);
            quad({Vec3{ax,y,bz},{bx,y,bz},{bx,y,az},{ax,y,az}},profile.surface,2,{0,1,0},1,1);
            constexpr int dx[4]={1,-1,0,0},dz[4]={0,0,1,-1};
            for(int f=0;f<4;++f){double bottom=h(x+dx[f],z+dz[f]);if(bottom>=y)continue;
                double top=y;
                while(top>bottom){
                    BlockId side=g.natural_material(profile,int(top)-1);double end=top-1;
                    // Keep the same metre edge lattice as adjacent top and
                    // side faces. Long merged vertical quads introduce
                    // T-junctions that can expose pinholes after rasterization.
                    if(f==0)quad({Vec3{bx,end,bz},{bx,end,az},{bx,top,az},{bx,top,bz}},side,0,{1,0,0},1,top-end);
                    if(f==1)quad({Vec3{ax,end,az},{ax,end,bz},{ax,top,bz},{ax,top,az}},side,1,{-1,0,0},1,top-end);
                    if(f==2)quad({Vec3{ax,end,bz},{bx,end,bz},{bx,top,bz},{ax,top,bz}},side,4,{0,0,1},1,top-end);
                    if(f==3)quad({Vec3{bx,end,az},{ax,end,az},{ax,top,az},{bx,top,az}},side,5,{0,0,-1},1,top-end);
                    top=end;
                }
            }
        }
    }
    if(step>1){
        auto base=static_cast<std::uint32_t>(m.vertices.size());int stride=cells+1;
        for(int z=0;z<=cells;++z)for(int x=0;x<=cells;++x){
            Vec3 n=normalized({double(h(x-1,z)-h(x+1,z)),double(step*2),double(h(x,z-1)-h(x,z+1))});
            int variant=static_cast<int>((static_cast<unsigned>(ox+x*step)*73856093U^static_cast<unsigned>(oz+z*step)*19349663U)%3);
            // Original texture means, spatially filtered on the same halo as
            // the heightfield. Color varies smoothly, rather than selecting a
            // single provoking-vertex material for a large distant triangle.
            m.vertices.push_back({float(x*step),float(h(x,z)),float(z*step),float(x*step),float(z*step),float(terrain_texture(surfaces[index(x,z)],2,variant)),filteredPayload(x,z),float(n.x),float(n.y),float(n.z),surfaceLight[index(x,z)]});
        }
        for(int z=0;z<cells;++z)for(int x=0;x<cells;++x){
            auto a=base+(z+1)*stride+x,b=a+1,c=base+z*stride+x+1,d=c-1;
            for(auto i:{a,b,c,a,c,d})m.indices.push_back(i);
        }
    }
    // Overlapping boundary skirts seal the coarse/fine T-junctions. They never
    // replace collision data; covered near fragments are discarded by a GPU mask.
    if(step>1)for(int i=0;i<cells;++i){
        double a=i*step,b=a+step;
        for(int edge=0;edge<4;++edge){
            int x0=edge==0?0:edge==1?cells:i,z0=edge==2?0:edge==3?cells:i;
            int x1=edge<2?x0:i+1,z1=edge<2?i+1:z0;
            double y0=h(x0,z0),y1=h(x1,z1);
            if(edge<2)quad({Vec3{edge==0?0.0:double(size),0,a},{edge==0?0.0:double(size),0,b},{edge==0?0.0:double(size),y1,b},{edge==0?0.0:double(size),y0,a}},BlockId::granite,0,{edge==0?-1.0:1.0,0,0},step,std::max(y0,y1));
            else quad({Vec3{a,0,edge==2?0.0:double(size)},{b,0,edge==2?0.0:double(size)},{b,y1,edge==2?0.0:double(size)},{a,y0,edge==2?0.0:double(size)}},BlockId::granite,4,{0,0,edge==2?-1.0:1.0},step,std::max(y0,y1));
        }
    }
    m.surface_low=1536;m.surface_high=0;for(int z=0;z<=cells;++z)for(int x=0;x<=cells;++x){m.surface_low=std::min(m.surface_low,float(h(x,z)));m.surface_high=std::max(m.surface_high,float(h(x,z)));}
    return m;
}
} // namespace ovirix
