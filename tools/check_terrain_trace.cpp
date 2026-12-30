// Recheck recorded Android positions against the original deterministic CPU world.
#include "world_generator.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
using namespace ovirix;
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--version"){std::cout<<WorldGenerator::version<<'\n';return 0;}
    if(argc!=3&&argc!=4){std::cerr<<"Usage: check_terrain_trace seed positions.csv [generatorVersion]\n";return 2;}
    WorldGenerator g(std::stoull(argv[1]),argc==4?unsigned(std::stoul(argv[3])):WorldGenerator::version);std::ifstream file(argv[2]);if(!file)return 2;
    std::string row;unsigned samples=0,grounded=0;
    while(std::getline(file,row)){
        double x,y,z;int ground;
        if(std::sscanf(row.c_str(),"%lf,%lf,%lf,%d",&x,&y,&z,&ground)!=4)return 2;
        ++samples;
        // Logs round to millimetres. Shrink the body by 1 cm to distinguish
        // actual penetration from textual rounding at a contact boundary.
        for(int by=int(std::floor(y+.01));by<=int(std::floor(y+1.79));++by)
        for(int bz=int(std::floor(z-.29));bz<=int(std::floor(z+.29));++bz)
        for(int bx=int(std::floor(x-.29));bx<=int(std::floor(x+.29));++bx)
            if(material(g.sample({bx,by,bz})).solid){std::cerr<<"FAIL body overlaps at sample="<<samples<<" player="<<x<<","<<y<<","<<z<<" block="<<bx<<","<<by<<","<<bz<<'\n';return 1;}
        if(ground){
            bool supported=false;
            for(int bz=int(std::floor(z-.301));bz<=int(std::floor(z+.301));++bz)
            for(int bx=int(std::floor(x-.301));bx<=int(std::floor(x+.301));++bx)
                supported=supported||material(g.sample({bx,int(std::floor(y-.02)),bz})).solid;
            if(!supported){std::cerr<<"FAIL grounded without support at sample="<<samples<<'\n';return 1;}
            ++grounded;
        }
    }
    if(!samples)return 2;
    std::cout<<"PASS Android trajectory: generator="<<g.algorithm()<<"; "<<samples<<" recorded bodies clear; "<<grounded<<" grounded samples supported; tolerance=1cm for millimetre logs\n";
}
