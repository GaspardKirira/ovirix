#include "world_generator.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace ovirix {
std::uint64_t WorldGenerator::value(int x,int y,int z,std::uint64_t salt) const {
    // Integer coordinate mixer for procedural noise, not a cryptographic primitive.
    auto n=seed_^salt;
    n+=static_cast<std::uint64_t>(static_cast<std::int64_t>(x))*0x9e3779b185ebca87ULL;
    n^=static_cast<std::uint64_t>(static_cast<std::int64_t>(y))*0xc2b2ae3d27d4eb4fULL;
    n+=static_cast<std::uint64_t>(static_cast<std::int64_t>(z))*0x165667b19e3779f9ULL;
    n^=n>>29;n*=0x319642b2d24d8ec3ULL;n^=n>>32;return n;
}
double WorldGenerator::noise(double x,double y,double z,std::uint64_t salt) const {
    int ix=static_cast<int>(std::floor(x)),iy=static_cast<int>(std::floor(y)),iz=static_cast<int>(std::floor(z));
    auto smooth=[](double t){return t*t*(3-2*t);};
    double u=smooth(x-ix),v=smooth(y-iy),w=smooth(z-iz),sum=0;
    for(int dz=0;dz<2;++dz)for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
        double sample=static_cast<double>(value(ix+dx,iy+dy,iz+dz,salt)>>40)/8388607.5-1;
        sum+=sample*(dx?u:1-u)*(dy?v:1-v)*(dz?w:1-w);
    }
    return sum;
}
int WorldGenerator::height(int x,int z) const {
    if(algorithm_>=2)return natural_height(x,z);
    double region=noise(x/320.0,0,z/320.0,71);
    double mountain=std::clamp((region+.1)*1.8,0.0,1.0);
    double hills=noise(x/64.0,0,z/64.0,19),detail=noise(x/19.0,0,z/19.0,39);
    double ridge=1-std::abs(noise(x/92.0,0,z/92.0,101));
    return std::clamp(static_cast<int>(28+hills*(3+mountain*9)+detail*2+mountain*mountain*45*ridge),9,82);
}
BlockId WorldGenerator::terrain(BlockPos p,int h) const {
    if(p.y<0||p.y>=96||p.y>h)return BlockId::air;
    if(p.y>3&&p.y<h-4&&noise(p.x/21.0,p.y/14.0,p.z/21.0,211)>.40&&noise(p.x/47.0,p.y/29.0,p.z/47.0,313)>-.05)return BlockId::air;
    return p.y==h?BlockId::grass:p.y>=h-3?BlockId::dirt:BlockId::stone;
}
bool WorldGenerator::tree(int cx,int cz,int& x,int& z,int& base,int& length) const {
    auto n=value(cx,0,cz,909);if(n%5>=2)return false;
    x=cx*10+2+static_cast<int>((n>>8)%6);z=cz*10+2+static_cast<int>((n>>16)%6);base=height(x,z)+1;length=4+static_cast<int>((n>>24)%3);
    auto eligible=[&]{
        if(algorithm_==1)return base<68;
        if(base>=440)return false;
        auto c=column(x,z);
        // Version 3 refines exposed soils without adding or removing any tree.
        return c.surface==BlockId::grass&&(algorithm_==2||
                (c.moisture<=.48&&!(c.height<105&&c.moisture>.28)));
    };
    return eligible()&&noise(x/80.0,0,z/80.0,812)>-.35&&std::abs(height(x+2,z)-base+1)<3&&std::abs(height(x,z+2)-base+1)<3;
}
BlockId WorldGenerator::sample(BlockPos p) const {
    auto id=algorithm_==1?terrain(p,height(p.x,p.z)):natural_block(p,column(p.x,p.z));if(id!=BlockId::air)return id;
    bool leaves=false;
    for(int cz=floor_div(p.z-3,10);cz<=floor_div(p.z+3,10);++cz)for(int cx=floor_div(p.x-3,10);cx<=floor_div(p.x+3,10);++cx){
        int x,z,b,l;if(!tree(cx,cz,x,z,b,l))continue;
        if(p.x==x&&p.z==z&&p.y>=b&&p.y<b+l)return BlockId::wood;
        int dy=p.y-(b+l-1),dx=std::abs(p.x-x),dz=std::abs(p.z-z);
        if(dy>=-1&&dy<=2&&dx<=2&&dz<=2&&dx+dz+std::abs(dy)<=4)leaves=true;
    }
    return leaves?BlockId::leaves:BlockId::air;
}
Chunk WorldGenerator::generate(ChunkPos pos) const {
    if(algorithm_>=2)return generate_natural(pos);
    Chunk c;auto o=origin(pos);
    for(int z=0;z<16;++z)for(int x=0;x<16;++x){int h=height(o.x+x,o.z+z);for(int y=0;y<16;++y)c.at(x,y,z)=terrain({o.x+x,o.y+y,o.z+z},h);}
    for(int cz=floor_div(o.z-3,10);cz<=floor_div(o.z+18,10);++cz)for(int cx=floor_div(o.x-3,10);cx<=floor_div(o.x+18,10);++cx){
        int rx,rz,b,l;if(!tree(cx,cz,rx,rz,b,l))continue;
        for(int y=std::max(o.y,b);y<std::min(o.y+16,b+l+2);++y)
        for(int z=std::max(o.z,rz-2);z<=std::min(o.z+15,rz+2);++z)
        for(int x=std::max(o.x,rx-2);x<=std::min(o.x+15,rx+2);++x){
            auto& id=c.at(x-o.x,y-o.y,z-o.z);if(id!=BlockId::air&&id!=BlockId::leaves)continue;
            if(x==rx&&z==rz&&y<b+l)id=BlockId::wood;
            else if(std::abs(x-rx)+std::abs(z-rz)+std::abs(y-(b+l-1))<=4&&y>=b+l-2)if(id==BlockId::air)id=BlockId::leaves;
        }
    }
    return c;
}
Vec3 WorldGenerator::safe_spawn() const {
    if(algorithm_>=2){
        for(int radius=0;radius<=4096;radius+=64)for(int z=-radius;z<=radius;z+=64)for(int x=-radius;x<=radius;x+=64){
            if(std::max(std::abs(x),std::abs(z))!=radius)continue;
            auto c=column(x,z);if(c.height<70||c.height>190||c.slope>.6)continue;
            try{return safe_spawn_near(x,z);}catch(const std::runtime_error&){}
        }
        return safe_spawn_near(0,0);
    }
    for(int r=0;r<128;++r)for(int z=-r;z<=r;++z)for(int x=-r;x<=r;++x){
        if(std::max(std::abs(x),std::abs(z))!=r)continue;
        int h=height(x,z);bool safe=true;
        for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
            if(std::abs(height(x+dx,z+dz)-h)>1)safe=false;
            for(int y=h+1;y<=h+3;++y)if(material(sample({x+dx,y,z+dz})).solid)safe=false;
        }
        if(safe)return {x+.5F,h+1.01F,z+.5F};
    }
    throw std::runtime_error("No safe spawn in bounded search");
}
} // namespace ovirix
