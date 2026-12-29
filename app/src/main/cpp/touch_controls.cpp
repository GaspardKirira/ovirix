#include "touch_controls.hpp"
#include <cmath>
namespace ovirix {
void TouchControls::down(int id,float x,float y) {
    auto l=control_layout(width_,height_);
    auto inside=[&](Vec2 p,float r){return (x-p.x)*(x-p.x)+(y-p.y)*(y-p.y)<=r*r;};
    if(stick_<0&&inside(l.stick,l.radius*1.5F)){stick_=id;move(id,x,y);}
    else if(jump_<0&&inside(l.jump,l.jump_radius)){jump_=id;state_.jump=true;}
    else if(run_<0&&inside(l.run,l.run_radius)){run_=id;state_.run=true;}
    else if(look_<0&&x>width_*.45F){look_=id;last_look_={x,y};}
}
void TouchControls::move(int id,float x,float y) {
    if(id==stick_){auto l=control_layout(width_,height_);state_.move={(x-l.stick.x)/l.radius,(l.stick.y-y)/l.radius};float n=std::sqrt(state_.move.x*state_.move.x+state_.move.y*state_.move.y);if(n>1){state_.move.x/=n;state_.move.y/=n;}}
    if(id==look_){state_.look.x+=(x-last_look_.x)*2.8F/height_;state_.look.y-=(y-last_look_.y)*2.8F/height_;last_look_={x,y};}
}
void TouchControls::up(int id) {
    if(id==stick_){stick_=-1;state_.move={};}if(id==look_)look_=-1;
    if(id==run_){run_=-1;state_.run=false;}if(id==jump_)jump_=-1;
}
void TouchControls::cancel(){stick_=look_=jump_=run_=-1;state_={};}
} // namespace ovirix
