#pragma once
#include "terrain_lod.hpp"
#include "player.hpp"
#include "touch_hud.hpp"
#include "terrain_volume.hpp"
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <map>
#include <optional>
namespace ovirix {
class VoxelRenderer final {
public:
    bool create(const World&);
    bool draw(int width,int height,const World&,const Player&,const TouchControls&,bool target);
    struct Metrics {
        double mesh_ms=0,upload_ms=0,lod_ms=0,render_ms=0,gpu_ms=-1;
        double volume_generation_ms=0,volume_upload_ms=0;
        unsigned drawn=0,uploads=0,lod_drawn=0,lod_occluded=0,lod_masked=0;
        unsigned draw_calls=0;
        bool volume_active=false;
        std::size_t resident=0,lod_nodes=0,lod_pending=0,gpu_bytes=0;
        int lod_near_level=-1;
    };
    void set_diagnostics(bool enabled,float fps){measurements_=enabled;hud_.diagnostics(enabled,fps);}
    const Metrics& metrics() const {return metrics_;}
    void release(bool context_valid) noexcept;
    bool context_lost() const {return context_lost_||hud_.lost();}
    void pause() {if(volume_worker_)volume_worker_->pause();}
private:
    struct GpuMesh {GLuint vao=0,vbo=0,ebo=0;GLsizei count=0,translucent=0;std::uint64_t revision=0;std::size_t bytes=0;float surface_low=0,surface_high=1536;};
    bool sync(const World&,const Player&);
    bool sync_lod(const WorldGenerator&,const Player&);
    bool scene_target(int width,int height);
    bool copy_near_coverage();
    bool sync_volume(const WorldGenerator&,const Player&);
    bool upload(const ChunkMesh&,GpuMesh&);
    void erase(GpuMesh&);
    Metrics metrics_{};
    bool measurements_=true;
    bool check(const char*);
    bool compile(GLenum,const char*,GLuint&);
    bool link(GLuint,GLuint,GLuint&);
    void begin_gpu_sample();
    void end_gpu_sample();
    GLuint program_=0,vertex_shader_=0,fragment_shader_=0,texture_=0,mask_=0;
    GLuint masked_program_=0,masked_fragment_=0;
    GLuint volume_program_=0,volume_fragment_=0,volume_blocks_=0,volume_heights_=0;
    struct VolumeLocations {GLint forward=-1,right=-1,up=-1,lens=-1,eye=-1,mask_eye=-1,mvp=-1,eye_local=-1;};
    VolumeLocations volume_locations_;
    std::unique_ptr<TerrainVolumeWorker> volume_worker_;
    std::optional<BlockPos> volume_origin_;
    bool volume_active_=false;
    GLuint sky_program_=0,sky_vertex_=0,sky_fragment_=0,sky_vao_=0;
    GLuint scene_fbo_=0,scene_color_=0,scene_depth_=0,blit_program_=0,blit_fragment_=0;
    GLuint near_coverage_=0;
    int scene_width_=0,scene_height_=0;
    struct Locations {GLint mvp=-1,offset=-1,eye_local=-1,distant=-1,mask_eye=-1,smooth=-1,material_phase=-1,volume_low=-1;};
    Locations plain_,masked_;
    GLint sky_forward_=-1,sky_right_=-1,sky_up_=-1,sky_aspect_=-1;
    std::array<GLuint,4> queries_{};
    std::array<bool,4> query_pending_{};
    unsigned query_slot_=0;
    bool query_active_=false;
    PFNGLGENQUERIESEXTPROC gen_queries_=nullptr;
    PFNGLDELETEQUERIESEXTPROC delete_queries_=nullptr;
    PFNGLBEGINQUERYEXTPROC begin_query_=nullptr;
    PFNGLENDQUERYEXTPROC end_query_=nullptr;
    PFNGLGETQUERYOBJECTUIVEXTPROC query_available_=nullptr;
    PFNGLGETQUERYOBJECTUI64VEXTPROC query_result_=nullptr;
    bool context_lost_=false;
    std::map<ChunkPos,GpuMesh> meshes_;
    std::map<LodKey,GpuMesh> landscape_;
    std::optional<LodPlan> plan_;
    ChunkPos planned_{2147483647,0,0};
    TouchHud hud_;
};
}
