#include "player.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace ovirix {
bool Player::overlaps(const World& w,Vec3 p) const {
    constexpr float eps=.0001F;
    for(int y=static_cast<int>(std::floor(p.y+eps));y<=static_cast<int>(std::floor(p.y+1.8F-eps));++y)
    for(int z=static_cast<int>(std::floor(p.z-.3F+eps));z<=static_cast<int>(std::floor(p.z+.3F-eps));++z)
    for(int x=static_cast<int>(std::floor(p.x-.3F+eps));x<=static_cast<int>(std::floor(p.x+.3F-eps));++x){
        BlockPos b{x,y,z};if(!w.chunks.contains(chunk_of(b))||material(w.block(b)).solid)return true;
    }
    return false;
}
void Player::step(const World& w,const InputState& input) {
    constexpr double dt=1.0/120;
    Vec3 wish{std::sin(yaw)*input.move.y+std::cos(yaw)*input.move.x,0,-std::cos(yaw)*input.move.y+std::sin(yaw)*input.move.x};
    if(dot(wish,wish)>1)wish=normalized(wish);
    float speed=input.run?6.0F:3.2F;velocity.x=wish.x*speed;velocity.z=wish.z*speed;
    if(pending_jump_&&grounded){velocity.y=7;grounded=false;++jumps;}pending_jump_=false;
    velocity.y=std::max(velocity.y-20*dt,-35.0);
    Vec3 before=position;position.x+=velocity.x*dt;
    if(overlaps(w,position)){position.x=before.x;if(velocity.x!=0)++wall_hits;velocity.x=0;}
    before=position;position.z+=velocity.z*dt;
    if(overlaps(w,position)){position.z=before.z;if(velocity.z!=0)++wall_hits;velocity.z=0;}
    bool was_grounded=grounded;grounded=false;before=position;position.y+=velocity.y*dt;
    if(overlaps(w,position)){
        // A 120 Hz step travels less than one voxel, even at terminal speed.
        // Resolve to the crossed voxel face instead of rolling back the whole
        // step: rollback left a gap and falsely reported a grounded player.
        const bool falling=velocity.y<0;
        const double contact=falling?std::ceil(position.y):std::floor(position.y+1.8)-1.8;
        const double low=std::min(before.y,position.y),high=std::max(before.y,position.y);
        position.y=std::clamp(contact,low,high);
        if(overlaps(w,position))position.y=before.y;
        grounded=falling&&std::abs(position.y-contact)<.0001;
        velocity.y=0;if(grounded&&!was_grounded)++landings;
    }
    ++steps;
}
void Player::advance(const World& w,InputState input,double seconds){
    yaw=std::remainder(yaw+input.look.x,6.283185307F);pitch=std::clamp(pitch+input.look.y,-1.45F,1.45F);
    pending_jump_=pending_jump_||input.jump;accumulator_+=std::clamp(seconds,0.0,.1);
    constexpr double dt=1.0/120;
    for(int n=0;accumulator_+1e-10>=dt&&n<12;++n){step(w,input);accumulator_-=dt;}
}
std::optional<RayHit> raycast(const World& w,Vec3 start,Vec3 direction,float reach){
    Vec3 d=normalized(direction);if(dot(d,d)<.5F)return {};
    BlockPos p{static_cast<int>(std::floor(start.x)),static_cast<int>(std::floor(start.y)),static_cast<int>(std::floor(start.z))},face{};
    const double inf=std::numeric_limits<double>::infinity();
    auto delta=[&](double v){return v==0?inf:std::abs(1/v);};
    auto first=[&](double s,double v,int b){return v==0?inf:((v>0?b+1.0:static_cast<double>(b))-s)/v;};
    double tx=first(start.x,d.x,p.x),ty=first(start.y,d.y,p.y),tz=first(start.z,d.z,p.z),distance=0;
    int sx=d.x>0?1:-1,sy=d.y>0?1:-1,sz=d.z>0?1:-1;
    for(int n=0;n<256&&distance<=reach;++n){
        if(material(w.block(p)).solid)return RayHit{p,face,static_cast<float>(distance)};
        if(tx<=ty&&tx<=tz){distance=tx;tx+=delta(d.x);p.x+=sx;face={-sx,0,0};}
        else if(ty<=tz){distance=ty;ty+=delta(d.y);p.y+=sy;face={0,-sy,0};}
        else{distance=tz;tz+=delta(d.z);p.z+=sz;face={0,0,-sz};}
    }
    return {};
}
World make_controller_world(){
    World w;
    for(int z=-16;z<32;++z)for(int x=-16;x<32;++x)for(int y=0;y<5;++y)w.set({x,y,z},y==4?BlockId::grass:y>=2?BlockId::dirt:BlockId::stone);
    for(int x=-3;x<=3;++x)for(int y=5;y<=8;++y)w.set({x,y,-4},BlockId::stone);
    for(int x=4;x<10;++x)w.set({x,5,0},BlockId::wood);
    for(int z=6;z<10;++z)for(int x=5;x<10;++x)for(int y=5;y<=6;++y)w.set({x,y,z},BlockId::dirt);
    return w;
}
} // namespace ovirix
