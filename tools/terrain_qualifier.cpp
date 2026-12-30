// Offline qualification utility only. No navigation/AI is linked into the game.
#include "world_generator.hpp"
#include "world_stream.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <limits>
#include <map>
#include <queue>
#include <unordered_map>
#include <vector>
using namespace ovirix;
struct Point {int x,z,h;};
struct Cell {int h;bool walk;};
struct Probe {
    WorldGenerator generator;
    std::unordered_map<std::uint64_t,Cell> cells;
    explicit Probe(std::uint64_t seed):generator(seed){}
    Cell cell(int x,int z){
        auto key=(std::uint64_t(static_cast<std::uint32_t>(x))<<32)|static_cast<std::uint32_t>(z);
        auto it=cells.find(key);if(it!=cells.end())return it->second;
        int h=generator.height(x,z);
        bool walk=generator.sample({x,h+1,z})==BlockId::air&&generator.sample({x,h+2,z})==BlockId::air&&generator.sample({x,h+3,z})==BlockId::air;
        Cell c{h,walk};cells.emplace(key,c);return c;
    }
};
int main(int argc,char**argv){
    if(argc<3){std::cerr<<"Usage: terrain_qualifier points SEED | route SEED output.csv [goalX goalZ]\n";return 2;}
    std::uint64_t seed=std::stoull(argv[2]);Probe probe(seed);auto& g=probe.generator;auto spawn=g.safe_spawn();
    std::cout<<"SEED "<<seed<<" GENERATOR "<<g.algorithm()<<" SPAWN "<<spawn.x<<","<<spawn.y<<","<<spawn.z<<"\n";
    if(std::string(argv[1])=="fingerprint"){
        WorldStream stream(seed,2);stream.bootstrap(spawn);
        std::cout<<"BOOTSTRAP chunks="<<stream.world.chunks.size()<<" fingerprint="<<world_fingerprint(stream.world)<<'\n';return 0;
    }
    if(std::string(argv[1])=="cave"){
        if(argc!=6){std::cerr<<"cave SEED centreX centreZ minimumDepth\n";return 2;}
        int bx=std::stoi(argv[3]),bz=std::stoi(argv[4]),minimum=std::stoi(argv[5]);
        for(int r=0;r<=256;r+=8)for(int z=bz-r;z<=bz+r;z+=8)for(int x=bx-r;x<=bx+r;x+=8){
            if(std::max(std::abs(x-bx),std::abs(z-bz))!=r)continue;
            int h=g.height(x,z);
            for(int y=h-minimum;y>=std::max(10,h-700);--y){
                if(!material(g.sample({x,y-1,z})).solid)continue;
                bool clear=true;for(int dz=-3;dz<=3&&clear;++dz)for(int dx=-3;dx<=3&&clear;++dx)for(int dy=0;dy<4;++dy)if(g.sample({x+dx,y+dy,z+dz})!=BlockId::air)clear=false;
                if(clear){std::cout<<"SITE deep-cave "<<x+.5<<","<<y+.01<<","<<z+.5<<" depth="<<h-y<<" surface="<<h<<"\n";return 0;}
            }
        }
        std::cerr<<"No safe deep chamber in bounded search\n";return 1;
    }
    if(std::string(argv[1])=="survey"){
        if(argc!=4)return 2;
        std::ofstream file(argv[3]);if(!file)return 1;
        file<<"x,z,height,surface,rock,slope,cold\n";
        int low=2000,high=0;std::map<int,unsigned> materials;
        for(int z=-8192;z<=8192;z+=128)for(int x=-8192;x<=8192;x+=128){
            auto c=g.column(x,z);low=std::min(low,c.height);high=std::max(high,c.height);++materials[static_cast<int>(c.surface)];
            file<<x<<','<<z<<','<<c.height<<','<<static_cast<int>(c.surface)<<','<<static_cast<int>(c.rock)<<','<<c.slope<<','<<c.cold<<'\n';
        }
        std::cout<<"SURVEY spacing=128m side=16384m samples=16641 min="<<low<<" max="<<high<<"\n";
        for(auto [id,count]:materials)std::cout<<"SURFACE "<<id<<" samples="<<count<<'\n';
        return 0;
    }
    struct Landmark {const char* name;int x=0,z=0,h=0;double score=1e30;};
    Landmark peak{"peak"},snow{"snow"},ice{"ice"},cliff{"cliff"},beach{"beach"},canyon{"canyon"},plain{"plain"};
    int sx=int(std::floor(spawn.x)),sz=int(std::floor(spawn.z));
    if(argc>=8){sx=std::stoi(argv[6]);sz=std::stoi(argv[7]);spawn={sx+.5,g.height(sx,sz)+1.01,sz+.5};}
    std::cout<<std::setprecision(12);
    for(int z=sz-4096;z<=sz+4096;z+=32)for(int x=sx-4096;x<=sx+4096;x+=32){
        auto c=g.column(x,z);double distance=std::hypot(x-sx,z-sz);
        auto offer=[&](Landmark& l,double score){if(score<l.score)l={l.name,x,z,c.height,score};};
        if(c.height>=spawn.y+300&&c.height<=spawn.y+800&&c.height>g.height(x-16,z)&&c.height>g.height(x+16,z)&&c.height>g.height(x,z-16)&&c.height>g.height(x,z+16))offer(peak,distance);
        if(c.surface==BlockId::snow&&c.slope<.75)offer(snow,distance);
        if(c.surface==BlockId::ice)offer(ice,distance);
        if(c.surface==BlockId::sand&&c.slope<.5)offer(beach,distance);
        if(c.slope>3)offer(cliff,distance);
        if(c.height<180&&c.slope<.3&&c.surface==BlockId::grass){
            bool open=true;for(int dz=-8;dz<=8;dz+=4)for(int dx=-8;dx<=8;dx+=4)for(int y=c.height+1;y<=c.height+7;y+=3)if(g.sample({x+dx,y,z+dz})==BlockId::wood||g.sample({x+dx,y,z+dz})==BlockId::leaves)open=false;
            if(open)offer(plain,distance);
        }
        int rim=std::max({g.height(x-64,z),g.height(x+64,z),g.height(x,z-64),g.height(x,z+64)});
        if(rim-c.height>=100)offer(canyon,distance);
    }
    for(auto l:{plain,peak,snow,ice,cliff,beach,canyon})if(l.score<1e29)std::cout<<"SITE "<<l.name<<" "<<l.x<<","<<l.h+1.01<<","<<l.z<<" distance="<<l.score<<"\n";
    if(std::string(argv[1])=="points"){
        bool found=false;
        for(int z=sz-512;z<=sz+512&&!found;z+=8)for(int x=sx-512;x<=sx+512&&!found;x+=8){
            int h=g.height(x,z);
            for(int y=h-24;y>=std::max(10,h-260)&&!found;--y){
                if(!material(g.sample({x,y-1,z})).solid)continue;
                bool clear=true;for(int dz=-3;dz<=3&&clear;++dz)for(int dx=-3;dx<=3&&clear;++dx)for(int dy=0;dy<4;++dy)if(g.sample({x+dx,y+dy,z+dz})!=BlockId::air)clear=false;
                if(clear){std::cout<<"SITE cave "<<x+.5<<","<<y+.01<<","<<z+.5<<" depth="<<h-y<<"\n";found=true;}
            }
        }
        return 0;
    }
    if(argc<4||std::string(argv[1])!="route")return 2;
    if(argc>=6){peak.x=std::stoi(argv[4]);peak.z=std::stoi(argv[5]);peak.h=g.height(peak.x,peak.z);peak.score=0;}
    if(peak.score>1e29){std::cerr<<"No nearby representative summit\n";return 1;}
    int step=4; if(const char* setting=std::getenv("OVIRIX_ROUTE_STEP"))step=std::clamp(std::atoi(setting),1,4);constexpr int margin=512;
    int minx=std::min(sx,peak.x)-margin,minz=std::min(sz,peak.z)-margin;
    int width=(std::max(sx,peak.x)+margin-minx)/step+1,depth=(std::max(sz,peak.z)+margin-minz)/step+1;
    auto point=[&](int index){return Point{minx+(index%width)*step,minz+(index/width)*step,0};};
    auto index=[&](int x,int z){return ((z-minz+step/2)/step)*width+(x-minx+step/2)/step;};
    int start=index(sx,sz),goal=index(peak.x,peak.z);
    auto target=point(goal);int targetHeight=g.height(target.x,target.z);
    std::vector<float> cost(std::size_t(width)*depth,std::numeric_limits<float>::infinity());std::vector<int> previous(cost.size(),-1);
    using Entry=std::pair<double,int>;std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> pending;
    auto heuristic=[&](int n){auto p=point(n);return std::hypot(p.x-target.x,p.z-target.z)+.6*std::abs(g.height(p.x,p.z)-targetHeight);};
    cost[start]=0;pending.push({heuristic(start),start});unsigned visited=0;
    while(!pending.empty()){
        auto [score,n]=pending.top();pending.pop();if(score>cost[n]+heuristic(n)+.001)continue;
        if(n==goal)break;if(++visited>2000000){std::cerr<<"Route search budget exhausted\n";return 1;}
        auto p=point(n);auto from=probe.cell(p.x,p.z);
        for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){if(dx==0&&dz==0)continue;
            int nx=n%width+dx,nz=n/width+dz;if(nx<0||nx>=width||nz<0||nz>=depth)continue;
            int next=nz*width+nx,last=from.h;bool pass=true;
            for(int k=1;k<=step;++k){auto c=probe.cell(p.x+dx*k,p.z+dz*k);if(!c.walk||std::abs(c.h-last)>1){pass=false;break;}
                if(dx&&dz){auto a=probe.cell(p.x+dx*k,p.z+dz*(k-1)),b=probe.cell(p.x+dx*(k-1),p.z+dz*k);if(!a.walk||!b.walk||std::abs(a.h-last)>1||std::abs(b.h-last)>1){pass=false;break;}}
                last=c.h;}
            if(!pass)continue;
            float distance=float(std::hypot(dx*step,dz*step)+.6*std::abs(last-from.h));
            if(cost[n]+distance<cost[next]){cost[next]=cost[n]+distance;previous[next]=n;pending.push({cost[next]+heuristic(next),next});}
        }
    }
    if(previous[goal]<0){std::cerr<<"No walkable route to summit\n";return 1;}
    std::vector<Point> path;for(int n=goal;n>=0;n=previous[n]){auto p=point(n);p.h=g.height(p.x,p.z);path.push_back(p);if(n==start)break;}
    std::reverse(path.begin(),path.end());std::ofstream file(argv[3]);if(!file)return 1;file<<std::setprecision(12);
    std::cout<<"ROUTE START "<<path.front().x<<","<<path.front().z<<" GOAL "<<path.back().x<<","<<path.back().z<<"\n";
    double length=0;for(std::size_t i=0;i<path.size();++i){auto p=path[i];file<<p.x+.5<<","<<p.h+1.01<<","<<p.z+.5<<"\n";if(i)length+=std::hypot(p.x-path[i-1].x,p.z-path[i-1].z);}
    std::cout<<"ROUTE points="<<path.size()<<" horizontal_length="<<length<<" rise="<<path.back().h-path.front().h<<" visited="<<visited<<" file="<<argv[3]<<"\n";
}
