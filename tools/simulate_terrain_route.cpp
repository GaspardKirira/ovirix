#include "world_stream.hpp"
#include "player.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <vector>
using namespace ovirix;
int main(int argc,char**argv){
    if(argc!=3){std::cerr<<"Usage: simulate_terrain_route seed route.csv\n";return 2;}
    std::vector<Vec3> path;std::ifstream file(argv[2]);std::string row;
    while(std::getline(file,row)){Vec3 p;if(std::sscanf(row.c_str(),"%lf,%lf,%lf",&p.x,&p.y,&p.z)==3)path.push_back(p);}
    if(path.size()<2)return 2;
    for(std::size_t i=1;i+1<path.size();){auto a=path[i-1],b=path[i],c=path[i+1];
        if(std::abs((b.x-a.x)*(c.z-b.z)-(b.z-a.z)*(c.x-b.x))<.001&&std::hypot(c.x-a.x,c.z-a.z)<=16)path.erase(path.begin()+i);else ++i;
    }
    WorldStream stream(std::stoull(argv[1]),2);stream.bootstrap(path.front());Player player;player.position=path.front();
    for(std::size_t n=0;n<stream.limit+120;++n){stream.update(player.position);player.advance(stream.world,{},1.0/60);}
    std::size_t next=1;int progress=0;
    for(int frame=0;frame<1800*60;++frame){
        if(next==path.size()){std::cout<<"SIMULATION PASS: route reached in "<<frame/60.0<<" virtual seconds; rise="<<player.position.y-path.front().y<<"; jumps="<<player.jumps<<"; resident="<<stream.world.chunks.size()<<"; generated="<<stream.generated<<"; unloaded="<<stream.unloaded<<"\n";return 0;}
        auto target=path[next];double distance=std::hypot(target.x-player.position.x,target.z-player.position.z);
        if(distance<.65&&std::abs(target.y-player.position.y)<.6&&player.grounded){++next;progress=frame;continue;}
        if(frame-progress>45*60){std::cerr<<"SIMULATION STALLED point="<<next<<" target="<<target.x<<","<<target.y<<","<<target.z<<" actual="<<player.position.x<<","<<player.position.y<<","<<player.position.z<<" grounded="<<player.grounded<<"\n";return 1;}
        InputState input;input.look.x=static_cast<float>(std::remainder(std::atan2(target.x-player.position.x,-(target.z-player.position.z))-player.yaw,6.283185307179586));
        float strength=target.y>player.position.y+.15?.28F:target.y<player.position.y-1?.55F:1.F;if(distance<2)strength=std::min(strength,.18F);
        input.move.y=strength;input.run=true;input.jump=frame%63==0;
        stream.update(player.position);player.advance(stream.world,input,1.0/60);
    }
    std::cerr<<"SIMULATION TIMEOUT\n";return 1;
}
