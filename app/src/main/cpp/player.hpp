#pragma once
#include "math.hpp"
#include "touch_controls.hpp"
#include "voxel_world.hpp"
#include <optional>

namespace ovirix {
struct RayHit { BlockPos block,face;float distance; };
std::optional<RayHit> raycast(const World&,Vec3 start,Vec3 direction,float reach=6);
struct Player {
    Vec3 position{0.5F,5.01F,1.5F},velocity{};
    float yaw=0,pitch=0;
    bool grounded=false;
    unsigned jumps=0,landings=0,wall_hits=0,steps=0;
    Vec3 eye() const { return position+Vec3{0,1.62F,0}; }
    Vec3 direction() const { return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)}; }
    void advance(const World&,InputState,double seconds);
    bool overlaps(const World&,Vec3 p) const;
    void reset_clock(){accumulator_=0;pending_jump_=false;}
private:
    double accumulator_=0;
    bool pending_jump_=false;
    void step(const World&,const InputState&);
};
World make_controller_world();
} // namespace ovirix
