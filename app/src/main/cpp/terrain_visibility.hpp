#pragma once
#include "math.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace ovirix {
// Conservative angular horizon for opaque heightfield tiles, visited near first.
// A tile contributes only its minimum surface height, and only after its entire
// footprint is nearer than the next candidate. Partial angular bins never occlude.
class TerrainVisibility {
    static constexpr int bins=256;
    static constexpr double pi=3.14159265358979323846;
    struct Pending {double distance,angle;int first,last;};
    std::array<double,bins> horizon_{};
    std::vector<Pending> pending_;
    double yaw_;
public:
    explicit TerrainVisibility(double yaw):yaw_(yaw){horizon_.fill(-pi/2);}
    bool visible(Vec3 low,Vec3 high){
        double nearest=std::hypot(std::max({low.x,0.0,-high.x}),std::max({low.z,0.0,-high.z}));
        double farthest=0;for(double x:{low.x,high.x})for(double z:{low.z,high.z})farthest=std::max(farthest,std::hypot(x,z));
        for(auto i=pending_.begin();i!=pending_.end();)if(i->distance<nearest){for(int b=i->first;b<=i->last;++b)horizon_[b]=std::max(horizon_[b],i->angle);i=pending_.erase(i);}else ++i;
        if(nearest<128)return true;
        double center=std::remainder(std::atan2((low.x+high.x)/2,-(low.z+high.z)/2)-yaw_,2*pi),left=pi*3,right=-pi*3;
        for(double x:{low.x,high.x})for(double z:{low.z,high.z}){double a=center+std::remainder(std::atan2(x,-z)-yaw_-center,2*pi);left=std::min(left,a);right=std::max(right,a);}
        if(left<=-pi||right>=pi||right-left>pi)return true;
        auto bin=[](double a){return (a+pi)*bins/(2*pi);};
        int first=std::clamp(int(std::floor(bin(left))),0,bins-1),last=std::clamp(int(std::floor(bin(right))),0,bins-1);
        double upper=std::atan2(high.y,high.y>=0?nearest:farthest);
        bool hidden=true;for(int b=first;b<=last;++b)if(horizon_[b]<upper+.0001){hidden=false;break;}
        if(hidden)return false;
        int fullFirst=std::clamp(int(std::ceil(bin(left))),0,bins-1),fullLast=std::clamp(int(std::floor(bin(right)))-1,0,bins-1);
        if(fullFirst<=fullLast)pending_.push_back({farthest,std::atan2(low.y,low.y>=0?farthest:nearest),fullFirst,fullLast});
        return true;
    }
};
}
