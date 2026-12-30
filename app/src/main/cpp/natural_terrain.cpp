#include "world_generator.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace ovirix {
namespace {
double smooth(double a,double b,double x){x=std::clamp((x-a)/(b-a),0.0,1.0);return x*x*(3-2*x);}
}
int WorldGenerator::natural_height(int x,int z) const {
    // Long wavelength provinces and warped ridge fields; all distances are metres.
    double wx=x+noise(x/2100.0,0,z/2100.0,1701)*360;
    double wz=z+noise(x/2100.0,0,z/2100.0,1703)*360;
    double province=noise(wx/2900,0,wz/2900,1801);
    double massif=smooth(-.16,.48,province);
    double ridge=1-std::abs(noise(wx/730,0,wz/730,1811));
    double secondary=1-std::abs(noise(wx/230,0,wz/230,1813));
    double hills=noise(wx/330,0,wz/330,1821)*15+noise(wx/65,0,wz/65,1823)*3;
    double plateau=smooth(.05,.5,noise(wx/1450,0,wz/1450,1831));
    double h=88+hills+plateau*62+massif*(250+510*std::pow(ridge,2.4)+secondary*70);
    // Broad drainage valleys separate massifs; local tectonic incision makes canyons.
    double drainage=std::abs(noise(wx/1150,0,wz/1150,1841));
    h-=(40+massif*155)*(1-smooth(.025,.18,drainage));
    double canyon=std::abs(noise(wx/780,0,wz/780,1843));
    double canyonProvince=smooth(.12,.48,noise(wx/2600,0,wz/2600,1847));
    h-=canyonProvince*(100+massif*130)*(1-smooth(.018,.065,canyon));
    // Sedimentary benches are softened at their edges rather than uniform stairs.
    double strata=std::floor(h/28)*28,within=h-strata;
    double bench=strata+28*smooth(8,25,within);
    h=h*(1-plateau*.38)+bench*plateau*.38;
    return std::clamp(static_cast<int>(std::floor(h)),18,1180);
}
TerrainColumn WorldGenerator::column(int x,int z) const {
    auto& entry=columns_[value(x,0,z,1999)%columns_.size()];
    if(entry.valid&&entry.x==x&&entry.z==z)return entry.column;
    TerrainColumn c;c.height=height(x,z);
    c.slope=std::max(std::abs(height(x+2,z)-height(x-2,z)),std::abs(height(x,z+2)-height(x,z-2)))/4.0;
    c.strata_offset=static_cast<int>(noise(x/540.0,0,z/540.0,1921)*26);
    c.moisture=noise(x/920.0,0,z/920.0,1901);
    c.cold=noise(x/2400.0,0,z/2400.0,1903);
    int province=std::clamp(static_cast<int>((noise(x/1900.0,0,z/1900.0,1911)+1)*2),0,3);
    constexpr BlockId rocks[]={BlockId::granite,BlockId::limestone,BlockId::slate,BlockId::basalt};
    c.rock=rocks[province];
    double snowline=615+c.cold*180;
    if(c.height-c.slope*38>snowline&&c.slope<2.4)c.surface=BlockId::snow;
    else if(c.cold<-.3&&c.height>430&&c.slope<.65)c.surface=BlockId::ice;
    else if(c.slope>1.3||c.height>snowline-85)c.surface=c.rock;
    else if(c.height<=68)c.surface=c.slope<.75?BlockId::sand:BlockId::gravel;
    else if(c.height<105&&c.moisture>.28&&
            (algorithm_==2||noise(x/12.0,0,z/12.0,1933)>.55-smooth(.28,.70,c.moisture)*.45))c.surface=BlockId::clay;
    else if(c.moisture>.48&&
            (algorithm_==2||noise(x/9.0,0,z/9.0,1931)>.60-smooth(.48,.85,c.moisture)*.50))c.surface=BlockId::humus;
    else c.surface=BlockId::grass;
    entry={x,z,true,c};return c;
}
BlockId WorldGenerator::natural_block(BlockPos p,const TerrainColumn& c) const {
    if(p.y<0||p.y>=world_height||p.y>c.height)return BlockId::air;
    int depth=c.height-p.y;
    // Large chambers and narrower interconnections, including natural cliff openings.
    if(p.y>8&&depth>3){
        double cavern=noise(p.x/73.0,p.y/37.0,p.z/73.0,2001);
        double tunnels=std::abs(noise(p.x/34.0,p.y/29.0,p.z/34.0,2003));
        if((cavern>.44&&noise(p.x/161.0,p.y/95.0,p.z/161.0,2005)>-.25)||
           (depth>12&&tunnels<.055&&noise(p.x/90.0,p.y/65.0,p.z/90.0,2007)>.12))return BlockId::air;
    }
    return natural_material(c,p.y);
}
BlockId WorldGenerator::natural_material(const TerrainColumn& c,int y) const {
    int depth=c.height-y;
    if(depth==0)return c.surface;
    if(depth<=3){
        if(c.surface==BlockId::grass||c.surface==BlockId::humus)return BlockId::dirt;
        if(c.surface==BlockId::sand||c.surface==BlockId::gravel||c.surface==BlockId::clay)return c.surface;
        if(c.surface==BlockId::snow)return depth<2?BlockId::snow:c.rock;
        if(c.surface==BlockId::ice)return BlockId::ice;
    }
    // Inclined, province-dependent geological strata, with a stable deeper basement.
    if(depth>100)return BlockId::basalt;
    int stratum=floor_div(y+c.strata_offset,36);
    if(stratum%5==0)return BlockId::limestone;
    if(stratum%5==1)return BlockId::slate;
    return c.rock;
}
Chunk WorldGenerator::generate_natural(ChunkPos pos) const {
    Chunk c;auto o=origin(pos);
    for(int z=0;z<16;++z)for(int x=0;x<16;++x){auto profile=column(o.x+x,o.z+z);
        for(int y=0;y<16;++y)c.at(x,y,z)=natural_block({o.x+x,o.y+y,o.z+z},profile);
    }
    // Preserve the phase-5 simple trees. No advanced vegetation is introduced.
    for(int cz=floor_div(o.z-3,10);cz<=floor_div(o.z+18,10);++cz)
    for(int cx=floor_div(o.x-3,10);cx<=floor_div(o.x+18,10);++cx){
        int rx,rz,b,l;if(!tree(cx,cz,rx,rz,b,l))continue;
        for(int y=std::max(o.y,b);y<std::min(o.y+16,b+l+2);++y)
        for(int z=std::max(o.z,rz-2);z<=std::min(o.z+15,rz+2);++z)
        for(int x=std::max(o.x,rx-2);x<=std::min(o.x+15,rx+2);++x){
            auto& id=c.at(x-o.x,y-o.y,z-o.z);if(id!=BlockId::air&&id!=BlockId::leaves)continue;
            if(x==rx&&z==rz&&y<b+l)id=BlockId::wood;
            else if(std::abs(x-rx)+std::abs(z-rz)+std::abs(y-(b+l-1))<=4&&y>=b+l-2)
                if(id==BlockId::air)id=BlockId::leaves;
        }
    }
    return c;
}
Vec3 WorldGenerator::safe_spawn_near(int bx,int bz) const {
    for(int r=0;r<=24;++r)for(int z=bz-r;z<=bz+r;++z)for(int x=bx-r;x<=bx+r;++x){
        if(std::max(std::abs(x-bx),std::abs(z-bz))!=r)continue;
        int h=height(x,z);bool safe=true;
        for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
            if(std::abs(height(x+dx,z+dz)-h)>1)safe=false;
            for(int y=h+1;y<=h+3;++y)if(material(sample({x+dx,y,z+dz})).solid)safe=false;
        }
        if(safe)return {x+.5,h+1.01,z+.5};
    }
    throw std::runtime_error("No safe spawn near requested terrain position");
}
} // namespace ovirix
