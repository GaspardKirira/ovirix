#include "terrain_textures.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace ovirix;
int main(int argc,char** argv){
    if(argc!=2){std::cerr<<"Usage: export_terrain_textures output-directory\n";return 2;}
    auto pixels=terrain_texture_pixels();std::filesystem::path output(argv[1]);std::filesystem::create_directories(output);
    constexpr const char* names[]={"grass_top","dirt","stone","wood_side","wood_end","grass_side","leaves","humus","clay","sand","gravel","granite","limestone","slate","basalt","snow_top","ice","snow_side"};
    for(int layer=0;layer<terrain_texture_layers;++layer){
        auto name=std::string(names[layer%terrain_texture_bases])+"_v"+std::to_string(layer/terrain_texture_bases+1)+".rgba";
        std::ofstream file(output/name,std::ios::binary);if(!file)return 1;
        for(int y=31;y>=0;--y)file.write(reinterpret_cast<const char*>(pixels.data()+((layer*32+y)*32)*4),32*4);
        if(!file)return 1;
    }
    std::cout<<"Exported "<<terrain_texture_layers<<" original 32x32 RGBA reference textures\n";
}
