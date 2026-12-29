#pragma once
#include "touch_controls.hpp"
#include <GLES3/gl3.h>
namespace ovirix {
class TouchHud {
public:
    bool create();
    bool draw(int width,int height,const TouchControls&,bool target);
    void release(bool valid);
    void diagnostics(bool enabled,float fps){diagnostics_=enabled;fps_=fps;}
    bool lost() const {return lost_;}
private:
    GLuint program_=0,vao_=0,vbo_=0;
    bool lost_=false;
    bool diagnostics_=true;
    float fps_=0;
};
}
