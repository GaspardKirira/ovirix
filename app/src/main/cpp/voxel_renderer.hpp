#pragma once
#include "chunk_mesh.hpp"
#include "math.hpp"
#include "player.hpp"
#include "touch_hud.hpp"
#include <GLES3/gl3.h>
#include <map>
namespace ovirix {
class VoxelRenderer final {
public:
    bool create(const World& world);
    bool draw(int width,int height,const World&,const Player&,const TouchControls&,bool target);
    struct Metrics { double mesh_ms=0,upload_ms=0;unsigned drawn=0,uploads=0;std::size_t resident=0; };
    void set_diagnostics(bool enabled,float fps){measurements_=enabled;hud_.diagnostics(enabled,fps);}
    const Metrics& metrics() const {return metrics_;}
    void release(bool context_valid) noexcept;
    bool context_lost() const { return context_lost_||hud_.lost(); }
private:
    struct GpuMesh { GLuint vao=0,vbo=0,ebo=0; GLsizei count=0; std::uint64_t revision=0; };
    bool sync(const World&,const Player&);
    Metrics metrics_;
    bool measurements_=true;
    bool check(const char* operation);
    bool compile(GLenum type,const char* source,GLuint& shader);
    GLuint program_=0,vertex_shader_=0,fragment_shader_=0,texture_=0;
    GLint mvp_=-1;
    bool context_lost_=false;
    std::map<ChunkPos,GpuMesh> meshes_;
    TouchHud hud_;
};
}
