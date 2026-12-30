#include "terrain_textures.hpp"
#include <algorithm>
#include <cmath>
namespace ovirix {
namespace {
std::uint32_t grain(unsigned x,unsigned y,unsigned seed){auto n=x*739393U+y*19349663U+seed*83492791U;n^=n>>13;n*=1274126177U;return n^(n>>16);}
}
int terrain_texture(BlockId id,int face,int variant){
    int layer=2;
    switch(id){
    case BlockId::grass:layer=face==2?0:face==3?1:5;break;
    case BlockId::dirt:layer=1;break;
    case BlockId::wood:layer=face==2||face==3?4:3;break;
    case BlockId::leaves:layer=6;break;
    case BlockId::humus:layer=7;break;
    case BlockId::clay:layer=8;break;
    case BlockId::sand:layer=9;break;
    case BlockId::gravel:layer=10;break;
    case BlockId::granite:layer=11;break;
    case BlockId::limestone:layer=12;break;
    case BlockId::slate:layer=13;break;
    case BlockId::basalt:layer=14;break;
    case BlockId::snow:layer=face==2?15:face==3?2:17;break;
    case BlockId::ice:layer=16;break;
    default:break;
    }
    return layer+terrain_texture_bases*(variant%terrain_texture_variants);
}
std::vector<std::uint8_t> terrain_texture_pixels(){
    // Authored procedural pixel motifs, independent of reference images/assets.
    constexpr int palette[terrain_texture_bases][3]={
        {103,127,64},{126,87,61},{121,128,134},{105,75,48},{149,111,70},{126,87,61},
        {64,100,58},{73,65,42},{164,110,92},{201,183,132},{133,135,126},{139,137,140},
        {178,175,151},{92,112,132},{64,76,78},{229,236,232},{126,187,202},{158,166,164}};
    std::vector<std::uint8_t> pixels(terrain_texture_size*terrain_texture_size*terrain_texture_layers*4);
    for(int layer=0;layer<terrain_texture_layers;++layer)for(int y=0;y<32;++y)for(int x=0;x<32;++x){
        int material=layer%terrain_texture_bases,v=layer/terrain_texture_bases;
        auto h=grain(x,y,layer+61),coarse=grain(x/3,y/3,layer+7);
        int n=static_cast<int>(h%13)-6+static_cast<int>(coarse%17)-8;
        int rgb[3]={palette[material][0],palette[material][1],palette[material][2]};
        if(material==0){n+=coarse%7<2?13:-3;if(h%29<3){rgb[0]+=12;rgb[1]+=11;rgb[2]-=8;}}
        if(material==1||material==7){n+=coarse%11<2?-13:0;if(h%37==0)n+=26;}
        if(material==3)n+=(x+static_cast<int>(grain(0,y/9,layer)%3))%7<2?-22:5;
        if(material==4){double r=std::hypot(x-14-v,y-16+v);n+=static_cast<int>(r*1.6)%5<2?-17:8;}
        if(material==5&&y>24+static_cast<int>(grain(x/2,0,layer)%5)){rgb[0]=palette[0][0];rgb[1]=palette[0][1];rgb[2]=palette[0][2];}
        if(material==6)n+=coarse%9<3?-18:7;
        if(material==8)n+=((y+static_cast<int>(grain(x/8,0,layer)%3))%11<2)?-18:3;
        if(material==9)n=static_cast<int>(h%15)-7+static_cast<int>(coarse%7)-3;
        if(material==10){int bx=(x+v*3)%8,by=(y+(x/8%2)*3)%8;n+=(bx==0||by==0)?-25:static_cast<int>(coarse%25)-9;}
        if(material==11){if(h%17<3)n-=35;else if(h%13<3)n+=29;rgb[0]+=coarse%7==0?12:0;}
        if(material==12)n+=((y+static_cast<int>(grain(x/8,0,layer)%3))%10<2)?-19:5;
        if(material==13)n+=(x+3*y+v*4)%17<3?-22:4;
        if(material==14)n+=(x+static_cast<int>(grain(0,y/7,layer)%3))%13<2?-25:3;
        if(material==15)n=static_cast<int>(h%11)-5+static_cast<int>(coarse%7)-3;
        if(material==16){n=static_cast<int>(h%9)-4;if((x+2*y+v*3)%23<2)n+=37;rgb[2]+=6;}
        if(material==17&&y>20+static_cast<int>(grain(x/4,0,layer)%4)){for(int c=0;c<3;++c)rgb[c]=palette[15][c];n/=2;}
        auto index=((layer*32+y)*32+x)*4;
        for(int c=0;c<3;++c)pixels[index+c]=static_cast<std::uint8_t>(std::clamp(rgb[c]+n,0,255));
        pixels[index+3]=material==16?210:255;
    }
    return pixels;
}
std::array<float,3> terrain_average_color(BlockId id,int face){
    static const auto means=[]{
        std::array<std::array<float,3>,terrain_texture_bases> result{};
        auto pixels=terrain_texture_pixels();
        for(int base=0;base<terrain_texture_bases;++base)for(int channel=0;channel<3;++channel){
            std::uint64_t sum=0;
            for(int variant=0;variant<terrain_texture_variants;++variant)for(int pixel=0;pixel<32*32;++pixel)
                sum+=pixels[((variant*terrain_texture_bases+base)*32*32+pixel)*4+channel];
            result[base][channel]=float(double(sum)/(terrain_texture_variants*32*32*255));
        }
        return result;
    }();
    return means[terrain_texture(id,face)%terrain_texture_bases];
}
}
