#pragma once
#include "math.hpp"
#include <algorithm>

namespace ovirix {
struct InputState { Vec2 move{},look{};bool jump=false,run=false; };
struct ControlLayout { Vec2 stick,jump,run;float radius,jump_radius,run_radius; };
inline ControlLayout control_layout(float w,float h) { return {{w*.14F,h*.76F},{w*.90F,h*.77F},{w*.79F,h*.83F},h*.115F,h*.075F,h*.06F}; }
class TouchControls {
public:
    void resize(float w,float h) { cancel();width_=w;height_=h; }
    void down(int id,float x,float y);
    void move(int id,float x,float y);
    void up(int id);
    void cancel();
    InputState take() { auto r=state_;state_.look={};state_.jump=false;return r; }
    const InputState& state() const { return state_; }
private:
    float width_=3120,height_=1440;
    int stick_=-1,look_=-1,jump_=-1,run_=-1;
    Vec2 last_look_{};
    InputState state_{};
};
} // namespace ovirix
