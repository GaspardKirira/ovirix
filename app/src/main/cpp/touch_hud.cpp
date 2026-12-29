#include "touch_hud.hpp"
#include <android/log.h>
#include <array>
#include <vector>
#include <cmath>
namespace ovirix {
bool TouchHud::create(){
    constexpr const char* vs="#version 300 es\nlayout(location=0) in vec2 p;layout(location=1) in vec4 c;out vec4 tint;void main(){gl_Position=vec4(p,0,1);tint=c;}";
    constexpr const char* fs="#version 300 es\nprecision mediump float;in vec4 tint;out vec4 color;void main(){color=tint;}";
    GLuint shaders[2]={glCreateShader(GL_VERTEX_SHADER),glCreateShader(GL_FRAGMENT_SHADER)};
    bool good=shaders[0]&&shaders[1];
    for(int i=0;i<2&&good;++i){const char* source=i==0?vs:fs;glShaderSource(shaders[i],1,&source,nullptr);glCompileShader(shaders[i]);GLint ok=0;glGetShaderiv(shaders[i],GL_COMPILE_STATUS,&ok);good=ok==GL_TRUE;}
    if(good){program_=glCreateProgram();good=program_!=0;}
    if(good){glAttachShader(program_,shaders[0]);glAttachShader(program_,shaders[1]);glLinkProgram(program_);GLint ok=0;glGetProgramiv(program_,GL_LINK_STATUS,&ok);good=ok==GL_TRUE;}
    GLenum error=glGetError();lost_=error==0x0507;
    if(!lost_)for(auto s:shaders)if(s)glDeleteShader(s);
    if(!good||error!=GL_NO_ERROR){__android_log_print(ANDROID_LOG_ERROR,"Ovirix","HUD program failed: GL=0x%x",error);return false;}
    glGenVertexArrays(1,&vao_);glGenBuffers(1,&vbo_);glBindVertexArray(vao_);glBindBuffer(GL_ARRAY_BUFFER,vbo_);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,6*sizeof(float),nullptr);glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,6*sizeof(float),reinterpret_cast<void*>(2*sizeof(float)));glEnableVertexAttribArray(1);
    glBindVertexArray(0);error=glGetError();lost_=error==0x0507;return vao_&&vbo_&&error==GL_NO_ERROR;
}
bool TouchHud::draw(int width,int height,const TouchControls& controls,bool target){
    std::vector<float> v;v.reserve(6000);
    auto vertex=[&](float x,float y,std::array<float,4> c){for(float f:{x/width*2-1,1-y/height*2,c[0],c[1],c[2],c[3]})v.push_back(f);};
    auto triangle=[&](Vec2 a,Vec2 b,Vec2 c,std::array<float,4> tint){vertex(a.x,a.y,tint);vertex(b.x,b.y,tint);vertex(c.x,c.y,tint);};
    auto rect=[&](float x,float y,float w,float h,std::array<float,4> tint){triangle({x,y},{x+w,y},{x+w,y+h},tint);triangle({x,y},{x+w,y+h},{x,y+h},tint);};
    auto ring=[&](Vec2 center,float r,float thickness,std::array<float,4> tint){for(int i=0;i<48;++i){float a=i*6.2831853F/48,b=(i+1)*6.2831853F/48;Vec2 p{center.x+std::cos(a)*r,center.y+std::sin(a)*r},q{center.x+std::cos(b)*r,center.y+std::sin(b)*r},s{center.x+std::cos(a)*(r-thickness),center.y+std::sin(a)*(r-thickness)},t{center.x+std::cos(b)*(r-thickness),center.y+std::sin(b)*(r-thickness)};triangle(p,q,t,tint);triangle(p,t,s,tint);}};
    const auto l=control_layout(width,height);const auto& input=controls.state();
    std::array<float,4> cyan{.4F,.95F,.84F,.70F},white{.95F,.98F,1,.82F},dim{.06F,.12F,.16F,.50F};
    ring(l.stick,l.radius,l.radius,dim);ring(l.stick,l.radius,3,cyan);
    Vec2 knob{l.stick.x+input.move.x*l.radius*.65F,l.stick.y-input.move.y*l.radius*.65F};ring(knob,l.radius*.24F,l.radius*.24F,cyan);
    ring(l.jump,l.jump_radius,l.jump_radius,dim);ring(l.jump,l.jump_radius,3,white);
    float s=l.jump_radius*.4F;rect(l.jump.x-s*.2F,l.jump.y-s*.1F,s*.4F,s,white);
    triangle({l.jump.x,l.jump.y-s},{l.jump.x+s,l.jump.y},{l.jump.x-s,l.jump.y},white);
    ring(l.run,l.run_radius,l.run_radius,dim);ring(l.run,l.run_radius,3,input.run?cyan:white);
    for(int i=0;i<2;++i){float y=l.run.y+(i-.5F)*l.run_radius*.6F;triangle({l.run.x,y-l.run_radius*.35F},{l.run.x+l.run_radius*.5F,y},{l.run.x-l.run_radius*.5F,y},input.run?cyan:white);}
    auto cross_tint=target?cyan:white;float cx=width*.5F,cy=height*.5F;
    rect(cx-13,cy-1,26,2,cross_tint);rect(cx-1,cy-13,2,26,cross_tint);
    if(diagnostics_){
        rect(18,18,205,57,dim);
        // Original geometric "FPS" label and seven-segment numeric diagnostics.
        float x=29,y=30;rect(x,y,3,30,white);rect(x,y,15,3,white);rect(x,y+13,12,3,white);
        x+=23;rect(x,y,3,30,white);rect(x,y,15,3,white);rect(x,y+13,15,3,white);rect(x+12,y,3,16,white);
        x+=23;rect(x,y,15,3,white);rect(x,y+13,15,3,white);rect(x,y+27,15,3,white);rect(x,y,3,15,white);rect(x+12,y+14,3,16,white);
        constexpr unsigned masks[10]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        int value=std::clamp(static_cast<int>(fps_+.5F),0,999);
        for(int i=0;i<3;++i){int divisor=i==0?100:i==1?10:1;unsigned mask=masks[value/divisor%10];float dx=111+i*31;
            if(mask&1)rect(dx,y,21,3,cyan);if(mask&2)rect(dx+18,y,3,15,cyan);if(mask&4)rect(dx+18,y+14,3,15,cyan);if(mask&8)rect(dx,y+27,21,3,cyan);if(mask&16)rect(dx,y+14,3,15,cyan);if(mask&32)rect(dx,y,3,15,cyan);if(mask&64)rect(dx,y+13,21,3,cyan);
        }
    }
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program_);glBindVertexArray(vao_);glBindBuffer(GL_ARRAY_BUFFER,vbo_);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(v.size()*sizeof(float)),v.data(),GL_STREAM_DRAW);glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(v.size()/6));
    glBindVertexArray(0);glUseProgram(0);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);
    GLenum error=glGetError();lost_=error==0x0507;if(error!=GL_NO_ERROR)__android_log_print(ANDROID_LOG_ERROR,"Ovirix","HUD draw GL error 0x%x",error);return error==GL_NO_ERROR;
}
void TouchHud::release(bool valid){
    if(valid&&!lost_){if(vao_)glDeleteVertexArrays(1,&vao_);if(vbo_)glDeleteBuffers(1,&vbo_);if(program_)glDeleteProgram(program_);}
    vao_=vbo_=program_=0;lost_=false;
}
}
