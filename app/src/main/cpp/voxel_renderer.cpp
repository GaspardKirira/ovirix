#include "voxel_renderer.hpp"
#include <android/log.h>
#include <array>
#include <cstddef>
#include <chrono>
#include <algorithm>
namespace ovirix {
namespace {
constexpr char vertex_source[]=R"glsl(#version 300 es
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in float layer;
layout(location=3) in float shade;
uniform mat4 mvp;
out vec2 texcoord;
flat out float tile;
out float brightness;
void main(){ gl_Position=mvp*vec4(position,1.0);texcoord=uv;tile=layer;brightness=shade; }
)glsl";
constexpr char fragment_source[]=R"glsl(#version 300 es
precision mediump float;
precision highp sampler2DArray;
in vec2 texcoord;
flat in float tile;
in float brightness;
uniform sampler2DArray tiles;
out vec4 color;
void main(){ color=vec4(texture(tiles,vec3(texcoord,tile)).rgb*brightness,1.0); }
)glsl";
}
bool VoxelRenderer::check(const char* operation) {
    const GLenum error = glGetError();
    if (error == GL_NO_ERROR) {
        return true;
    }
    // GL_CONTEXT_LOST is 0x0507 (robustness extension / ES 3.2).
    context_lost_ = context_lost_ || error == 0x0507;
    __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "OpenGL error: %s: 0x%04x",
            operation, error);
    return false;
}

bool VoxelRenderer::compile(GLenum type, const char* source, GLuint& shader) {
    shader = glCreateShader(type);
    if (!check("glCreateShader") || shader == 0) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "Shader allocation failed");
        return false;
    }
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!check("shader compile/status") || compiled != GL_TRUE) {
        if (!context_lost_) {
            std::array<GLchar, 2048> log{};
            glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
            check("glGetShaderInfoLog");
            __android_log_print(ANDROID_LOG_ERROR, "Ovirix",
                    "Shader compilation failed (log limited to 2047 bytes): %s", log.data());
        }
        // Keep the name for release(), including partial initialization.
        return false;
    }
    __android_log_print(ANDROID_LOG_INFO, "Ovirix", "%s shader compiled (GLSL ES 3.00)",
            type == GL_VERTEX_SHADER ? "Vertex" : "Fragment");
    return true;
}


bool VoxelRenderer::create(const World& world) {
    context_lost_=false;
    if(!compile(GL_VERTEX_SHADER,vertex_source,vertex_shader_) || !compile(GL_FRAGMENT_SHADER,fragment_source,fragment_shader_))return false;
    program_=glCreateProgram();if(!check("create program")||!program_)return false;
    glAttachShader(program_,vertex_shader_);glAttachShader(program_,fragment_shader_);glLinkProgram(program_);
    GLint linked=0;glGetProgramiv(program_,GL_LINK_STATUS,&linked);
    if(!check("link voxel program")||!linked){std::array<char,2048> log{};if(!context_lost_)glGetProgramInfoLog(program_,2048,nullptr,log.data());__android_log_print(ANDROID_LOG_ERROR,"Ovirix","Voxel link failed: %s",log.data());return false;}
    mvp_=glGetUniformLocation(program_,"mvp");GLint sampler=glGetUniformLocation(program_,"tiles");
    if(!check("uniform locations")||mvp_<0||sampler<0)return false;
    glUseProgram(program_);glUniform1i(sampler,0);glUseProgram(0);
    std::array<unsigned char,8*8*4*7> pixels{};
    constexpr int palette[7][3]={{80,143,49},{127,88,52},{126,132,140},{137,92,46},{166,122,68},{127,88,52},{49,119,52}};
    for(int l=0;l<7;++l)for(int y=0;y<8;++y)for(int x=0;x<8;++x){
        int layer=l==5&&y>=6?0:l;
        int noise=(x*19+y*31+l*11)%17-8;
        if(l==3)noise+=(x%3==0?-20:9);
        if(l==4)noise+=((x-4)*(x-4)+(y-4)*(y-4))%5<2?-18:8;
        for(int c=0;c<3;++c)pixels[((l*8+y)*8+x)*4+c]=static_cast<unsigned char>(palette[layer][c]+noise);
        pixels[((l*8+y)*8+x)*4+3]=255;
    }
    glGenTextures(1,&texture_);if(!check("texture allocation")||!texture_)return false;
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,texture_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_RGBA8,8,8,7,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
    if(!check("original texture array upload"))return false;
    glValidateProgram(program_);GLint valid=0;glGetProgramiv(program_,GL_VALIDATE_STATUS,&valid);
    if(!check("voxel program validation")||!valid)return false;
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CCW);
    if(!check("depth and culling configuration"))return false;
    __android_log_print(ANDROID_LOG_INFO,"Ovirix","Voxel renderer ready: streaming CPU chunks=%zu; indexed; depth; CCW culling; seven original textures",world.chunks.size());
    return hud_.create();
}
bool VoxelRenderer::sync(const World& world,const Player& player){
    for(auto it=meshes_.begin();it!=meshes_.end();){if(!world.chunks.contains(it->first)){auto gpu=it->second;if(gpu.vao)glDeleteVertexArrays(1,&gpu.vao);if(gpu.vbo)glDeleteBuffers(1,&gpu.vbo);if(gpu.ebo)glDeleteBuffers(1,&gpu.ebo);it=meshes_.erase(it);}else ++it;}
    std::vector<ChunkPos> dirty;
    auto revision=[&](ChunkPos pos){auto it=world.revisions.find(pos);return it==world.revisions.end()?std::uint64_t{0}:it->second;};
    for(const auto& [pos,chunk]:world.chunks){(void)chunk;auto it=meshes_.find(pos);if(it==meshes_.end()||it->second.revision!=revision(pos))dirty.push_back(pos);}
    auto score=[&](ChunkPos p){auto o=origin(p);float dx=o.x+8-player.position.x,dy=o.y+8-player.position.y,dz=o.z+8-player.position.z;return dx*dx+dy*dy+dz*dz;};
    std::sort(dirty.begin(),dirty.end(),[&](auto a,auto b){return score(a)!=score(b)?score(a)<score(b):a<b;});
    unsigned budget=2;
    for(auto pos:dirty){if(!budget--)break;
        auto begin=measurements_?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};auto mesh=mesh_chunk(world,pos);auto built=measurements_?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
        metrics_.mesh_ms=measurements_?std::chrono::duration<double,std::milli>(built-begin).count():0;
        auto& gpu=meshes_[pos];gpu.count=static_cast<GLsizei>(mesh.indices.size());
        if(!gpu.vao)glGenVertexArrays(1,&gpu.vao);if(!gpu.vbo)glGenBuffers(1,&gpu.vbo);if(!gpu.ebo)glGenBuffers(1,&gpu.ebo);
        if(!check("stream chunk object allocation")||!gpu.vao||!gpu.vbo||!gpu.ebo)return false;
        glBindVertexArray(gpu.vao);glBindBuffer(GL_ARRAY_BUFFER,gpu.vbo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu.ebo);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.vertices.size()*sizeof(VoxelVertex)),mesh.vertices.data(),GL_STATIC_DRAW);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.indices.size()*sizeof(std::uint32_t)),mesh.indices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(VoxelVertex),nullptr);glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(VoxelVertex),reinterpret_cast<void*>(offsetof(VoxelVertex,u)));glEnableVertexAttribArray(1);
        glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(VoxelVertex),reinterpret_cast<void*>(offsetof(VoxelVertex,layer)));glEnableVertexAttribArray(2);
        glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(VoxelVertex),reinterpret_cast<void*>(offsetof(VoxelVertex,shade)));glEnableVertexAttribArray(3);
        if(!check("stream mesh upload"))return false;
        gpu.revision=revision(pos);++metrics_.uploads;
        metrics_.upload_ms=measurements_?std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-built).count():0;
    }
    metrics_.resident=meshes_.size();glBindVertexArray(0);return check("stream mesh synchronization");
}
bool VoxelRenderer::draw(int width,int height,const World& world,const Player& player,const TouchControls& controls,bool target){
    if(!sync(world,player))return false;
    metrics_.drawn=0;
    glViewport(0,0,width,height);glClearColor(0.40F,0.64F,0.85F,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(program_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,texture_);
    const auto pv=perspective(1.05F,static_cast<float>(width)/height,0.1F,180.0F)*look_at(player.eye(),player.eye()+player.direction());
    for(const auto& [pos,gpu]:meshes_){auto o=origin(pos);if(!gpu.count||!aabb_visible(pv,{static_cast<float>(o.x),static_cast<float>(o.y),static_cast<float>(o.z)},{static_cast<float>(o.x+16),static_cast<float>(o.y+16),static_cast<float>(o.z+16)}))continue;++metrics_.drawn;auto matrix=pv*translation({static_cast<float>(o.x),static_cast<float>(o.y),static_cast<float>(o.z)});glUniformMatrix4fv(mvp_,1,GL_FALSE,matrix.v.data());glBindVertexArray(gpu.vao);glDrawElements(GL_TRIANGLES,gpu.count,GL_UNSIGNED_INT,nullptr);}
    glBindVertexArray(0);glUseProgram(0);if(!check("voxel indexed draw"))return false;return hud_.draw(width,height,controls,target);
}
void VoxelRenderer::release(bool context_valid) noexcept {
    const bool lost=context_lost_||hud_.lost();
    hud_.release(context_valid&&!lost);
    bool owned=program_||texture_||!meshes_.empty();
    if(context_valid&&!lost){
        for(const auto& [pos,gpu]:meshes_){(void)pos;if(gpu.vao)glDeleteVertexArrays(1,&gpu.vao);if(gpu.vbo)glDeleteBuffers(1,&gpu.vbo);if(gpu.ebo)glDeleteBuffers(1,&gpu.ebo);}
        if(texture_)glDeleteTextures(1,&texture_);
        if(program_)glDeleteProgram(program_);if(vertex_shader_)glDeleteShader(vertex_shader_);if(fragment_shader_)glDeleteShader(fragment_shader_);
        if(owned)check("delete voxel GL resources");
    }
    if(owned)__android_log_print(ANDROID_LOG_INFO,"Ovirix","Voxel GL resources released: meshes=%zu current=%d",meshes_.size(),context_valid&&!lost);
    meshes_.clear();program_=vertex_shader_=fragment_shader_=texture_=0;context_lost_=false;
}
}
