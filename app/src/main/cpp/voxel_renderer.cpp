#include "voxel_renderer.hpp"
#include "terrain_textures.hpp"
#include "terrain_visibility.hpp"
#include <android/log.h>
#include <EGL/egl.h>
#include <array>
#include <cstddef>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <string_view>
#include <string>
#include <exception>
namespace ovirix {
namespace {
constexpr char vertex_source[]=R"glsl(#version 300 es
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in float layer;
layout(location=3) in float ao;
layout(location=4) in vec4 packedNormal;
layout(location=5) in vec3 filteredColor;
uniform mat4 mvp;
uniform vec3 offset;
uniform vec3 eyeLocal;
uniform highp int smoothTerrain;
uniform highp int distant;
out vec2 texcoord;
flat out float tile;
out float ambient;
out vec3 relative;
out vec3 facing;
out vec3 distantColor;
out float fogAmount;
out float tintAmount;
out float detailBlend;
out float terrainLight;
uniform vec2 materialPhase;
void main(){
    vec3 local=position+offset;
    relative=local-eyeLocal;gl_Position=mvp*vec4(local,1);texcoord=uv;tile=layer;
    ambient=distant==1?1.:ao;facing=packedNormal.xyz;distantColor=filteredColor;
    float d=length(relative);
    detailBlend=smoothstep(48.,112.,d);
    terrainLight=packedNormal.w;
    fogAmount=1.-exp(-pow(d/3300.,1.6));
    fogAmount=mix(fogAmount,1.,smoothstep(5500.,7600.,d));
    tintAmount=.97+.03*sin(relative.x*.12+materialPhase.x)*sin(relative.z*.13+materialPhase.y);
}
)glsl";
constexpr char fragment_source[]=R"glsl(#version 300 es
precision highp float;
precision highp sampler2DArray;
precision highp sampler3D;
in vec2 texcoord;
flat in float tile;
in float ambient;
in vec3 relative;
in vec3 facing;
in vec3 distantColor;
in float fogAmount;
in float tintAmount;
in float detailBlend;
in float terrainLight;
uniform sampler2DArray tiles;
uniform sampler3D detailMask;
uniform vec3 volumeLow;
uniform vec3 maskEye;
uniform highp int distant;
uniform highp int smoothTerrain;
out vec4 color;
void main(){
    vec3 n=normalize(facing);
    #ifdef DETAIL_MASK
    if(distant==1){
        // The local volumetric LOD owns this region, including cave roofs.
        if(all(greaterThan(relative,volumeLow))&&all(lessThan(relative,volumeLow+384.)))discard;
        ivec3 cell=ivec3(floor((relative+maskEye-n*.03)/16.));
        if(all(greaterThanEqual(cell,ivec3(0)))&&all(lessThan(cell,ivec3(16,96,16))))
            if(texelFetch(detailMask,cell,0).r>.5)discard;
    }
    #endif
    vec4 texel;
    if(distant==1&&smoothTerrain==1)texel=vec4(distantColor,1.);
    else {
        texel=texture(tiles,vec3(texcoord,tile));
        // Fade the contrasting metre ledges into the same filtered palette
        // before the heightfield LOD boundary, including snow/rock slopes.
    }
    float sunlight=max(dot(n,normalize(vec3(.35,.82,.28))),0.);
    float shade=(.43+.57*sunlight)*ambient;
    vec3 base=texel.rgb*shade;
    if(distant==1){
        vec3 filtered=distantColor*terrainLight;
        base=smoothTerrain==1?filtered:mix(base,filtered,detailBlend);
    }
    // Fog and broad tint are smoothly interpolated from the terrain grid.
    // Near voxels retain metre-level evaluation; no per-pixel sine/pow/exp.
    base*=tintAmount;
    vec3 haze=vec3(.70,.77,.81);
    color=vec4(mix(base,haze,clamp(fogAmount,0.,1.)),distant==1?1.:texel.a);
}
)glsl";
constexpr char sky_vertex[]=R"glsl(#version 300 es
out vec2 screen;
void main(){vec2 p=gl_VertexID==0?vec2(-1,-1):gl_VertexID==1?vec2(3,-1):vec2(-1,3);screen=p;gl_Position=vec4(p,1,1);}
)glsl";
constexpr char sky_fragment[]=R"glsl(#version 300 es
precision highp float;
in vec2 screen;
uniform vec3 forward,rightward,upward;
uniform float aspect;
out vec4 color;
void main(){
    vec3 ray=normalize(forward+(screen.x*aspect*rightward+screen.y*upward)*.579);
    vec3 sky=mix(vec3(.70,.77,.81),vec3(.27,.48,.73),smoothstep(-.025,.70,ray.y));
    float sun=max(dot(ray,normalize(vec3(.35,.82,.28))),0.);
    sky+=vec3(.21,.17,.10)*pow(sun,48.);
    sky=mix(sky,vec3(1.,.96,.82),smoothstep(.99945,.9998,sun));
    // Fixed high cloud wisps: no time, weather simulation or external imagery.
    vec2 cloudPlane=ray.xz/max(ray.y,.08)*3.;
    float wisps=.55*sin(cloudPlane.x*.50+cloudPlane.y*.13)+.35*sin(cloudPlane.y*.90-cloudPlane.x*.20)+.10*sin(cloudPlane.x*.85);
    sky=mix(sky,vec3(.88,.89,.89),smoothstep(.60,.87,wisps)*smoothstep(.08,.25,ray.y)*.26);
    color=vec4(sky,1);
}
)glsl";
constexpr char blit_fragment[]=R"glsl(#version 300 es
precision mediump float;
in vec2 screen;
uniform sampler2D scene;
out vec4 color;
void main(){color=texture(scene,screen*.5+.5);}
)glsl";
constexpr char volume_fragment[]=R"glsl(#version 300 es
precision highp float;
precision highp usampler3D;
precision highp usampler2D;
precision highp sampler3D;
in vec2 screen;
uniform vec3 forward,rightward,upward;
uniform vec2 lens;
uniform vec3 eyeVolume,maskEye,eyeLocal;
uniform mat4 mvp;
uniform usampler3D volumeBlocks;
uniform usampler2D volumeHeights;
uniform sampler3D detailMask;
uniform sampler2D nearCoverage;
uniform vec3 palette[16];
out vec4 color;
void main(){
    // Writing gl_FragDepth can defer stencil rejection on a mobile GPU.
    // Read a detached copy of the exact foreground coverage before the DDA;
    // sampling the active framebuffer attachment would be undefined feedback.
    if(texture(nearCoverage,screen*.5+.5).a>.5)discard;
    vec3 ray=normalize(forward+screen.x*lens.x*rightward+screen.y*lens.y*upward);
    ivec3 cell=ivec3(floor(eyeVolume/4.));
    ivec3 stride=ivec3(sign(ray));
    vec3 delta=4./max(abs(ray),vec3(1.e-9));
    vec3 next=(vec3(cell)+step(vec3(0.),ray))*4.;
    vec3 crossing=(next-eyeVolume)/mix(vec3(1.e-9),ray,greaterThan(abs(ray),vec3(1.e-9)));
    crossing=max(crossing,vec3(0.));
    float distance=0.;vec3 normal=-ray;uint material=0u;
    for(int i=0;i<289;++i){
        if(any(lessThan(cell,ivec3(0)))||any(greaterThanEqual(cell,ivec3(96))))break;
        material=texelFetch(volumeBlocks,cell,0).r;
        // Skip cells represented by current exact meshes, even if a centre
        // sample overestimates a nearby wall. The grids share chunk edges.
        ivec3 exactCell=ivec3(floor((vec3(cell)*4.+2.-eyeVolume+maskEye)/16.));
        bool detailed=false;
        if(all(greaterThanEqual(exactCell,ivec3(0)))&&all(lessThan(exactCell,ivec3(16,96,16))))
            detailed=texelFetch(detailMask,exactCell,0).r>.5;
        if(material!=0u&&!detailed)break;
        material=0u;
        int axis=crossing.x<crossing.y?(crossing.x<crossing.z?0:2):(crossing.y<crossing.z?1:2);
        distance=crossing[axis];crossing[axis]+=delta[axis];cell[axis]+=stride[axis];
        normal=vec3(0.);normal[axis]=-float(stride[axis]);
    }
    vec3 relative=ray*distance;
    vec3 haze=vec3(.09,.105,.12);
    if(material==0u){
        ivec2 xz=clamp(ivec2((eyeVolume+relative).xz/4.),ivec2(0),ivec2(95));
        float height=float(texelFetch(volumeHeights,xz,0).r);
        // Preserve actual outdoor openings. An underground view beyond the
        // bounded volume ends in distance haze, not a heightfield skirt.
        float worldY=maskEye.y+relative.y;
        if(worldY>height+1.)discard;
        color=vec4(haze,1.);
    }else{
        float light=.43+.57*max(dot(normal,normalize(vec3(.35,.82,.28))),0.);
        color=vec4(mix(palette[int(material)]*light,haze,smoothstep(96.,152.,distance)),1.);
    }
    vec4 projected=mvp*vec4(eyeLocal+relative,1.);
    gl_FragDepth=projected.z/projected.w*.5+.5;
}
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


bool VoxelRenderer::link(GLuint v,GLuint f,GLuint& program){
    program=glCreateProgram();if(!check("create program")||!program)return false;
    glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!check("link terrain program")||!ok){std::array<char,2048> log{};if(!context_lost_)glGetProgramInfoLog(program,2048,nullptr,log.data());__android_log_print(ANDROID_LOG_ERROR,"Ovirix","Terrain program link failed: %s",log.data());return false;}return true;
}
bool VoxelRenderer::create(const World& world){
    context_lost_=false;
    if(!compile(GL_VERTEX_SHADER,vertex_source,vertex_shader_)||!compile(GL_FRAGMENT_SHADER,fragment_source,fragment_shader_)||!link(vertex_shader_,fragment_shader_,program_))return false;
    if(!compile(GL_VERTEX_SHADER,sky_vertex,sky_vertex_)||!compile(GL_FRAGMENT_SHADER,sky_fragment,sky_fragment_)||!link(sky_vertex_,sky_fragment_,sky_program_))return false;
    if(!compile(GL_FRAGMENT_SHADER,blit_fragment,blit_fragment_)||!link(sky_vertex_,blit_fragment_,blit_program_))return false;
    if(!compile(GL_FRAGMENT_SHADER,volume_fragment,volume_fragment_)||!link(sky_vertex_,volume_fragment_,volume_program_))return false;
    glUseProgram(volume_program_);
    auto& vl=volume_locations_;
    vl.forward=glGetUniformLocation(volume_program_,"forward");vl.right=glGetUniformLocation(volume_program_,"rightward");vl.up=glGetUniformLocation(volume_program_,"upward");
    vl.lens=glGetUniformLocation(volume_program_,"lens");vl.eye=glGetUniformLocation(volume_program_,"eyeVolume");vl.mask_eye=glGetUniformLocation(volume_program_,"maskEye");
    vl.mvp=glGetUniformLocation(volume_program_,"mvp");vl.eye_local=glGetUniformLocation(volume_program_,"eyeLocal");
    for(GLint location:{vl.forward,vl.right,vl.up,vl.lens,vl.eye,vl.mask_eye,vl.mvp,vl.eye_local})if(location<0)return false;
    for(auto [name,unit]:{std::pair{"detailMask",1},std::pair{"volumeBlocks",2},std::pair{"volumeHeights",3},std::pair{"nearCoverage",4}}){
        const GLint loc=glGetUniformLocation(volume_program_,name);if(loc<0)return false;glUniform1i(loc,unit);
    }
    std::array<float,16*3> palette{};
    for(int i=0;i<16;++i){auto rgb=terrain_average_color(BlockId(i));std::copy(rgb.begin(),rgb.end(),palette.begin()+i*3);}
    const GLint paletteLocation=glGetUniformLocation(volume_program_,"palette[0]");if(paletteLocation<0)return false;
    glUniform3fv(paletteLocation,16,palette.data());
    glUseProgram(blit_program_);GLint sceneSampler=glGetUniformLocation(blit_program_,"scene");
    if(sceneSampler<0||!check("scene resolve uniform"))return false;
    glUniform1i(sceneSampler,0);
    // Most geometry cannot overlap the detailed volume. Its shader contains
    // no discard, allowing efficient early depth writes on the mobile tiler.
    std::string maskedSource=fragment_source;
    maskedSource.insert(maskedSource.find('\n')+1,"#define DETAIL_MASK 1\n");
    if(!compile(GL_FRAGMENT_SHADER,maskedSource.c_str(),masked_fragment_)||!link(vertex_shader_,masked_fragment_,masked_program_))return false;
    auto locate=[&](GLuint program,Locations& loc,bool needsMask){
        loc.mvp=glGetUniformLocation(program,"mvp");loc.offset=glGetUniformLocation(program,"offset");
        loc.eye_local=glGetUniformLocation(program,"eyeLocal");
        loc.distant=glGetUniformLocation(program,"distant");loc.mask_eye=glGetUniformLocation(program,"maskEye");
        loc.smooth=glGetUniformLocation(program,"smoothTerrain");loc.material_phase=glGetUniformLocation(program,"materialPhase");
        loc.volume_low=glGetUniformLocation(program,"volumeLow");
        GLint sampler=glGetUniformLocation(program,"tiles"),maskSampler=glGetUniformLocation(program,"detailMask");
        if(loc.mvp<0||loc.offset<0||loc.eye_local<0||loc.distant<0||loc.smooth<0||loc.material_phase<0||sampler<0||(needsMask&&(maskSampler<0||loc.mask_eye<0||loc.volume_low<0)))return false;
        glUseProgram(program);glUniform1i(sampler,0);if(maskSampler>=0)glUniform1i(maskSampler,1);return true;
    };
    sky_forward_=glGetUniformLocation(sky_program_,"forward");sky_right_=glGetUniformLocation(sky_program_,"rightward");sky_up_=glGetUniformLocation(sky_program_,"upward");sky_aspect_=glGetUniformLocation(sky_program_,"aspect");
    if(!locate(program_,plain_,false)||!locate(masked_program_,masked_,true)||sky_forward_<0||sky_right_<0||sky_up_<0||sky_aspect_<0||!check("cached terrain uniforms"))return false;
    glUseProgram(0);
    auto pixels=terrain_texture_pixels();
    glGenTextures(1,&texture_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,texture_);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY,6,GL_RGBA8,32,32,terrain_texture_layers);
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,0,32,32,terrain_texture_layers,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_NEAREST_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glGenTextures(1,&mask_);glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_3D,mask_);glTexStorage3D(GL_TEXTURE_3D,1,GL_R8,16,96,16);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);glActiveTexture(GL_TEXTURE0);
    glGenVertexArrays(1,&sky_vao_);
    GLint extensions=0;glGetIntegerv(GL_NUM_EXTENSIONS,&extensions);bool timer=false;
    for(GLint i=0;i<extensions;++i){auto text=glGetStringi(GL_EXTENSIONS,i);if(text&&std::string_view(reinterpret_cast<const char*>(text))=="GL_EXT_disjoint_timer_query")timer=true;}
    if(timer){
        gen_queries_=reinterpret_cast<PFNGLGENQUERIESEXTPROC>(eglGetProcAddress("glGenQueriesEXT"));
        delete_queries_=reinterpret_cast<PFNGLDELETEQUERIESEXTPROC>(eglGetProcAddress("glDeleteQueriesEXT"));
        begin_query_=reinterpret_cast<PFNGLBEGINQUERYEXTPROC>(eglGetProcAddress("glBeginQueryEXT"));
        end_query_=reinterpret_cast<PFNGLENDQUERYEXTPROC>(eglGetProcAddress("glEndQueryEXT"));
        query_available_=reinterpret_cast<PFNGLGETQUERYOBJECTUIVEXTPROC>(eglGetProcAddress("glGetQueryObjectuivEXT"));
        query_result_=reinterpret_cast<PFNGLGETQUERYOBJECTUI64VEXTPROC>(eglGetProcAddress("glGetQueryObjectui64vEXT"));
        timer=gen_queries_&&delete_queries_&&begin_query_&&end_query_&&query_available_&&query_result_;
        if(timer)gen_queries_(queries_.size(),queries_.data());
    }
    __android_log_print(ANDROID_LOG_INFO,"Ovirix","GPU elapsed query supported: %d (asynchronous, disjoint samples discarded)",timer);
    for(GLuint p:{program_,masked_program_,sky_program_,volume_program_,blit_program_}){glValidateProgram(p);GLint valid=0;glGetProgramiv(p,GL_VALIDATE_STATUS,&valid);if(!valid){__android_log_write(ANDROID_LOG_ERROR,"Ovirix","Terrain/sky/volume/resolve shader validation failed");return false;}}

    if(!check("original 32px texture mipmaps and detail mask")||!texture_||!mask_||!sky_vao_)return false;
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CCW);
    __android_log_print(ANDROID_LOG_INFO,"Ovirix","Terrain renderer ready: CPU=%zu; original 32x32 textures=%d; mipmaps; sunlight; AO; atmosphere; LOD cap=%zu",world.chunks.size(),terrain_texture_layers,LodPlan::max_nodes);
    return hud_.create()&&check("terrain renderer initialization");
}
void VoxelRenderer::erase(GpuMesh& m){
    if(m.vao)glDeleteVertexArrays(1,&m.vao);if(m.vbo)glDeleteBuffers(1,&m.vbo);if(m.ebo)glDeleteBuffers(1,&m.ebo);m={};
}
bool VoxelRenderer::upload(const ChunkMesh& cpu,GpuMesh& gpu){
    if(!gpu.vao)glGenVertexArrays(1,&gpu.vao);if(!gpu.vbo)glGenBuffers(1,&gpu.vbo);if(!gpu.ebo)glGenBuffers(1,&gpu.ebo);
    if(!check("terrain object allocation")||!gpu.vao||!gpu.vbo||!gpu.ebo)return false;
    std::vector<std::uint32_t> indices=cpu.indices;indices.insert(indices.end(),cpu.translucent.begin(),cpu.translucent.end());
    glBindVertexArray(gpu.vao);glBindBuffer(GL_ARRAY_BUFFER,gpu.vbo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu.ebo);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(cpu.vertices.size()*sizeof(VoxelVertex)),cpu.vertices.data(),GL_STATIC_DRAW);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(indices.size()*sizeof(std::uint32_t)),indices.data(),GL_STATIC_DRAW);
    constexpr GLint counts[]={3,2,1,1,4};constexpr std::size_t offsets[]={offsetof(VoxelVertex,x),offsetof(VoxelVertex,u),offsetof(VoxelVertex,layer),offsetof(VoxelVertex,shade),offsetof(VoxelVertex,nx)};
    for(GLuint i=0;i<5;++i){glVertexAttribPointer(i,counts[i],i==4?GL_BYTE:GL_FLOAT,i==4?GL_TRUE:GL_FALSE,sizeof(VoxelVertex),reinterpret_cast<void*>(offsets[i]));glEnableVertexAttribArray(i);}
    glVertexAttribPointer(5,3,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(VoxelVertex),reinterpret_cast<void*>(offsetof(VoxelVertex,shade)));glEnableVertexAttribArray(5);
    gpu.surface_low=cpu.surface_low;gpu.surface_high=cpu.surface_high;
    gpu.count=static_cast<GLsizei>(cpu.indices.size());gpu.translucent=static_cast<GLsizei>(cpu.translucent.size());gpu.bytes=cpu.vertices.size()*sizeof(VoxelVertex)+indices.size()*sizeof(std::uint32_t);++metrics_.uploads;
    return check("terrain indexed mesh upload");
}
bool VoxelRenderer::sync(const World& world,const Player& player){
    for(auto i=meshes_.begin();i!=meshes_.end();)if(!world.chunks.contains(i->first)){erase(i->second);i=meshes_.erase(i);}else ++i;
    std::vector<ChunkPos> dirty;auto revision=[&](ChunkPos p){auto i=world.revisions.find(p);return i==world.revisions.end()?std::uint64_t{0}:i->second;};
    for(const auto& [p,c]:world.chunks){(void)c;auto i=meshes_.find(p);if(i==meshes_.end()||i->second.revision!=revision(p))dirty.push_back(p);}
    auto score=[&](ChunkPos p){auto o=origin(p);Vec3 d{ o.x+8-player.position.x,o.y+8-player.position.y,o.z+8-player.position.z};return dot(d,d);};
    std::sort(dirty.begin(),dirty.end(),[&](auto a,auto b){return score(a)!=score(b)?score(a)<score(b):a<b;});
    auto batch=std::chrono::steady_clock::now();unsigned budget=2;
    for(auto p:dirty){if(!budget--)break;auto begin=std::chrono::steady_clock::now();auto cpu=mesh_chunk(world,p);auto built=std::chrono::steady_clock::now();
        auto& gpu=meshes_[p];if(!upload(cpu,gpu))return false;gpu.revision=revision(p);
        if(measurements_){metrics_.mesh_ms=std::chrono::duration<double,std::milli>(built-begin).count();metrics_.upload_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-built).count();}
        if(std::chrono::steady_clock::now()-batch>std::chrono::milliseconds(4))break;
    }
    metrics_.resident=meshes_.size();glBindVertexArray(0);return check("near voxel synchronization");
}
bool VoxelRenderer::sync_lod(const WorldGenerator& generator,const Player& player){
    ChunkPos center{floor_div(static_cast<int>(std::floor(player.position.x))),0,floor_div(static_cast<int>(std::floor(player.position.z)))};
    if(!plan_||center!=planned_){plan_.emplace(player.position);planned_=center;
        for(auto i=landscape_.begin();i!=landscape_.end();)if(!plan_->nodes.contains(i->first)){erase(i->second);i=landscape_.erase(i);}else ++i;
    }
    auto ready=[&](LodKey key){return landscape_.contains(key);};
    auto work=select_lod_work(*plan_,player.position,ready);metrics_.lod_pending=work.pending;
    if(work.next){auto begin=std::chrono::steady_clock::now();auto cpu=terrain_lod_mesh(generator,*work.next);if(!upload(cpu,landscape_[*work.next]))return false;
        if(measurements_)metrics_.lod_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();}
    auto cover=lod_cover_at(*plan_,player.position,ready);metrics_.lod_near_level=cover?cover->level:-1;
    metrics_.lod_nodes=landscape_.size();glBindVertexArray(0);return check("progressive LOD synchronization");
}
bool VoxelRenderer::sync_volume(const WorldGenerator& generator,const Player& player){
    const auto eye=player.eye();
    const double cover=generator.height(int(std::floor(eye.x)),int(std::floor(eye.z)))-eye.y;
    if(cover<16){if(volume_worker_)volume_worker_->pause();volume_active_=false;return true;}
    if(cover<=32&&!volume_active_)return true;
    if(!volume_worker_){
        try {volume_worker_=std::make_unique<TerrainVolumeWorker>(generator.seed(),generator.algorithm());}
        catch(const std::exception& error){
            __android_log_print(ANDROID_LOG_ERROR,"Ovirix","Cavern worker creation failed: %s",error.what());return false;
        }
    }
    volume_worker_->request(TerrainVolume::origin_for(eye));
    if(volume_worker_->failed()){
        __android_log_write(ANDROID_LOG_ERROR,"Ovirix","Cavern volume generation failed");return false;
    }
    auto ready=volume_worker_->ready();
    if(ready&&(!volume_origin_||*volume_origin_!=ready->origin)){
        const auto uploadStart=std::chrono::steady_clock::now();
        if(!volume_blocks_){
            glGenTextures(1,&volume_blocks_);glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_3D,volume_blocks_);
            glTexStorage3D(GL_TEXTURE_3D,1,GL_R8UI,96,96,96);
            glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
            glGenTextures(1,&volume_heights_);glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,volume_heights_);
            glTexStorage2D(GL_TEXTURE_2D,1,GL_R16UI,96,96);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
        if(!volume_blocks_||!volume_heights_||!check("allocate cavern volume textures"))return false;
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_3D,volume_blocks_);
        glTexSubImage3D(GL_TEXTURE_3D,0,0,0,0,96,96,96,GL_RED_INTEGER,GL_UNSIGNED_BYTE,ready->blocks.data());
        glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,volume_heights_);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,96,96,GL_RED_INTEGER,GL_UNSIGNED_SHORT,ready->heights.data());
        glActiveTexture(GL_TEXTURE0);
        if(!check("publish cavern volume"))return false;
        volume_origin_=ready->origin;
        metrics_.volume_generation_ms=ready->generation_ms;
        metrics_.volume_upload_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-uploadStart).count();
        __android_log_print(ANDROID_LOG_INFO,"Ovirix","Cavern LOD: origin=%d,%d,%d extent=384 step=4 CPU_bytes=%zu GPU_bytes=%zu generation_ms=%.3f upload_cpu_ms=%.3f",ready->origin.x,ready->origin.y,ready->origin.z,ready->blocks.size()+ready->heights.size()*2,ready->blocks.size()+ready->heights.size()*2,ready->generation_ms,metrics_.volume_upload_ms);
    }
    volume_active_=volume_origin_&&eye.x>volume_origin_->x+16&&eye.x<volume_origin_->x+368&&
        eye.y>volume_origin_->y+16&&eye.y<volume_origin_->y+368&&eye.z>volume_origin_->z+16&&eye.z<volume_origin_->z+368;
    return true;
}
bool VoxelRenderer::scene_target(int width,int height){
    // The measured bottleneck is GPU rasterization at 4.49 million pixels.
    // Bound the 3D target to 1920x1080, retaining native-resolution controls.
    const double scale=std::min({1.0,1920.0/width,1080.0/height});
    const int w=std::max(1,int(width*scale)),h=std::max(1,int(height*scale));
    if(scene_fbo_&&w==scene_width_&&h==scene_height_){glBindFramebuffer(GL_FRAMEBUFFER,scene_fbo_);return check("bind scene target");}
    if(scene_fbo_)glDeleteFramebuffers(1,&scene_fbo_);
    if(scene_color_)glDeleteTextures(1,&scene_color_);
    if(scene_depth_)glDeleteRenderbuffers(1,&scene_depth_);
    if(near_coverage_)glDeleteTextures(1,&near_coverage_);near_coverage_=0;
    scene_fbo_=scene_color_=scene_depth_=0;scene_width_=scene_height_=0;
    if(!check("release resized scene target"))return false;
    glGenFramebuffers(1,&scene_fbo_);glGenTextures(1,&scene_color_);glGenRenderbuffers(1,&scene_depth_);
    if(!check("allocate scene target names")||!scene_fbo_||!scene_color_||!scene_depth_)return false;
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,scene_color_);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,w,h);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    if(!check("allocate scene color"))return false;
    glBindRenderbuffer(GL_RENDERBUFFER,scene_depth_);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,w,h);
    if(!check("allocate scene depth"))return false;
    glBindFramebuffer(GL_FRAMEBUFFER,scene_fbo_);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,scene_color_,0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,scene_depth_);
    if(!check("attach scene target")||glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
        __android_log_write(ANDROID_LOG_ERROR,"Ovirix","Scene framebuffer incomplete");return false;
    }
    if(!check("validate scene framebuffer"))return false;
    scene_width_=w;scene_height_=h;
    __android_log_print(ANDROID_LOG_INFO,"Ovirix","Terrain resolution: %dx%d; native controls: %dx%d; presentation target=32Hz",w,h,width,height);
    return true;
}
bool VoxelRenderer::copy_near_coverage(){
    if(!near_coverage_){
        glGenTextures(1,&near_coverage_);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,near_coverage_);
        glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,scene_width_,scene_height_);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    if(!near_coverage_||!check("allocate detached near coverage"))return false;
    glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,near_coverage_);
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,scene_width_,scene_height_);
    glActiveTexture(GL_TEXTURE0);
    return check("copy exact foreground coverage without framebuffer feedback");
}
bool VoxelRenderer::draw(int width,int height,const World& world,const Player& player,const TouchControls& controls,bool target){
    auto renderStart=std::chrono::steady_clock::now();
    if(!sync(world,player))return false;
    if(world.generator&&!sync_lod(*world.generator,player))return false;
    if(world.generator&&!sync_volume(*world.generator,player))return false;
    metrics_.volume_active=volume_active_;
    metrics_.drawn=metrics_.lod_drawn=metrics_.lod_occluded=metrics_.lod_masked=0;
    if(!scene_target(width,height))return false;
    glViewport(0,0,scene_width_,scene_height_);glClearColor(.70F,.77F,.81F,volume_active_?0:1);
    glStencilMask(0xff);glClearStencil(0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    auto direction=player.direction(),right=normalized(cross(direction,{0,1,0})),up=cross(right,direction);
    glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);glUseProgram(program_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,texture_);
    const auto eye=player.eye();
    int mx=floor_div(static_cast<int>(std::floor(eye.x)))-8,mz=floor_div(static_cast<int>(std::floor(eye.z)))-8;
    std::array<std::uint8_t,16*96*16> mask{};
    for(const auto& [p,gpu]:meshes_){int x=p.x-mx,z=p.z-mz;auto r=world.revisions.find(p);bool fresh=r==world.revisions.end()||r->second==gpu.revision;
        if(x>=0&&x<16&&z>=0&&z<16&&p.y>=0&&p.y<96&&fresh)mask[(z*96+p.y)*16+x]=255;
    }
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_3D,mask_);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glTexSubImage3D(GL_TEXTURE_3D,0,0,0,0,16,96,16,GL_RED,GL_UNSIGNED_BYTE,mask.data());glActiveTexture(GL_TEXTURE0);
    const auto projection=perspective(1.05F,static_cast<float>(width)/height,.12F,9000);
    const auto pv=projection*look_at({},direction);
    // Integer mesh coordinates must reach the common view transform with
    // identical bits, regardless of the owning chunk/LOD. Subtracting the
    // fractional eye separately in each mesh offset can round a shared edge
    // differently and expose subpixel gaps in an otherwise opaque cliff.
    const Vec3 renderOrigin{std::floor(eye.x/16)*16,std::floor(eye.y/16)*16,std::floor(eye.z/16)*16};
    const Vec3 eyeLocal=eye-renderOrigin;
    const auto renderPv=projection*look_at(eyeLocal,eyeLocal+direction);
    for(auto [program,loc]:{std::pair{program_,plain_},std::pair{masked_program_,masked_}}){
        glUseProgram(program);glUniformMatrix4fv(loc.mvp,1,GL_FALSE,renderPv.v.data());
        glUniform3f(loc.eye_local,eyeLocal.x,eyeLocal.y,eyeLocal.z);
        glUniform3f(loc.mask_eye,eye.x-mx*16,eye.y,eye.z-mz*16);
        glUniform2f(loc.material_phase,std::remainder(eye.x*.12,6.283185307179586),std::remainder(eye.z*.13,6.283185307179586));
        if(volume_active_)glUniform3f(loc.volume_low,volume_origin_->x-eye.x,volume_origin_->y-eye.y,volume_origin_->z-eye.z);
        else glUniform3f(loc.volume_low,1.e20F,1.e20F,1.e20F);
    }
    glUseProgram(program_);GLuint activeProgram=program_;
    auto place=[&](Vec3 o,const Locations& loc){Vec3 local=o-renderOrigin;glUniform3f(loc.offset,local.x,local.y,local.z);};
    begin_gpu_sample();
    // Fill the depth buffer with exact foreground geometry first. This avoids
    // shading the distant surface through every foreground voxel and tree.
    glUniform1i(plain_.distant,0);glUniform1i(plain_.smooth,0);
    if(volume_active_){glEnable(GL_STENCIL_TEST);glStencilFunc(GL_ALWAYS,1,0xff);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);}
    std::vector<std::pair<ChunkPos,const GpuMesh*>> transparent;
    for(const auto& [p,gpu]:meshes_){auto o=origin(p);Vec3 pos{double(o.x),double(o.y),double(o.z)},low=pos-eye,high=low+Vec3{16,16,16};
        if(!aabb_visible(pv,low,high))continue;
        if(gpu.count){place(pos,plain_);glBindVertexArray(gpu.vao);glDrawElements(GL_TRIANGLES,gpu.count,GL_UNSIGNED_INT,nullptr);++metrics_.drawn;}
        if(gpu.translucent)transparent.push_back({p,&gpu});
    }
    glDisable(GL_STENCIL_TEST);glStencilMask(0);
    if(volume_active_&&!copy_near_coverage()){if(!context_lost_)end_gpu_sample();return false;}
    int lowX=2147483647,lowZ=2147483647,highX=-2147483647,highZ=-2147483647;
    for(const auto& [p,gpu]:meshes_){(void)gpu;lowX=std::min(lowX,p.x*16);lowZ=std::min(lowZ,p.z*16);highX=std::max(highX,(p.x+1)*16);highZ=std::max(highZ,(p.z+1)*16);}
    std::vector<LodKey> visibleNodes;
    if(plan_){
        auto collect=[&](auto&& self,LodKey k)->void{
            auto it=landscape_.find(k);if(it==landscape_.end())return;
            if(plan_->branches.contains(k)){
                bool ready=true;for(int z=0;z<2;++z)for(int x=0;x<2;++x)ready=ready&&landscape_.contains({k.x*2+x,k.z*2+z,k.level-1});
                if(ready){for(int z=0;z<2;++z)for(int x=0;x<2;++x)self(self,{k.x*2+x,k.z*2+z,k.level-1});return;}
            }
            Vec3 low{double(k.x)*k.size()-eye.x,-eye.y,double(k.z)*k.size()-eye.z},high=low+Vec3{double(k.size()),it->second.surface_high,double(k.size())};
            if(aabb_visible(pv,low,high))visibleNodes.push_back(k);
        };
        for(auto k:plan_->roots)collect(collect,k);
    }
    std::sort(visibleNodes.begin(),visibleNodes.end(),[&](auto a,auto b){return lod_distance(a,eye)<lod_distance(b,eye);});
    TerrainVisibility visibility(player.yaw);
    for(auto k:visibleNodes){const auto& gpu=landscape_.at(k);Vec3 o{double(k.x)*k.size(),0,double(k.z)*k.size()},low=o-eye,high=low+Vec3{double(k.size()),gpu.surface_high,double(k.size())};low.y+=gpu.surface_low;
        if(!visibility.visible(low,high)){++metrics_.lod_occluded;continue;}
        bool needsMask=o.x<highX&&o.x+k.size()>lowX&&o.z<highZ&&o.z+k.size()>lowZ;
        if(volume_active_)needsMask=needsMask||(o.x<volume_origin_->x+384&&o.x+k.size()>volume_origin_->x&&o.z<volume_origin_->z+384&&o.z+k.size()>volume_origin_->z);
        GLuint selected=needsMask?masked_program_:program_;const auto& loc=needsMask?masked_:plain_;
        if(activeProgram!=selected){glUseProgram(selected);activeProgram=selected;}
        place(o,loc);glUniform1i(loc.distant,1);glUniform1i(loc.smooth,k.level>1?1:0);
        glBindVertexArray(gpu.vao);glDrawElements(GL_TRIANGLES,gpu.count,GL_UNSIGNED_INT,nullptr);++metrics_.lod_drawn;if(needsMask)++metrics_.lod_masked;
    }
    // Draw only uncovered sky pixels, then transparent static ice and the HUD.
    glUseProgram(sky_program_);glBindVertexArray(sky_vao_);glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);glDepthFunc(GL_LEQUAL);
    auto skyVec=[&](GLint location,Vec3 v){glUniform3f(location,v.x,v.y,v.z);};
    skyVec(sky_forward_,direction);skyVec(sky_right_,right);skyVec(sky_up_,up);glUniform1f(sky_aspect_,static_cast<float>(width)/height);glDrawArrays(GL_TRIANGLES,0,3);
    if(volume_active_){
        glUseProgram(volume_program_);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
        glEnable(GL_STENCIL_TEST);glStencilFunc(GL_EQUAL,0,0xff);glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
        const auto& v=volume_locations_;
        skyVec(v.forward,direction);skyVec(v.right,right);skyVec(v.up,up);
        glUniform2f(v.lens,1/projection.v[0],1/projection.v[5]);
        glUniform3f(v.eye,eye.x-volume_origin_->x,eye.y-volume_origin_->y,eye.z-volume_origin_->z);
        glUniform3f(v.mask_eye,eye.x-mx*16,eye.y,eye.z-mz*16);
        skyVec(v.eye_local,eyeLocal);glUniformMatrix4fv(v.mvp,1,GL_FALSE,renderPv.v.data());
        glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_3D,volume_blocks_);
        glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,volume_heights_);
        glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,near_coverage_);
        glDrawArrays(GL_TRIANGLES,0,3);glDisable(GL_STENCIL_TEST);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,texture_);
    }
    glDepthFunc(GL_LESS);glEnable(GL_CULL_FACE);glUseProgram(program_);glUniform1i(plain_.distant,0);glUniform1i(plain_.smooth,0);
    auto distance=[&](ChunkPos p){auto o=origin(p);return dot(Vec3{o.x+8-eye.x,o.y+8-eye.y,o.z+8-eye.z},Vec3{o.x+8-eye.x,o.y+8-eye.y,o.z+8-eye.z});};
    std::sort(transparent.begin(),transparent.end(),[&](auto a,auto b){return distance(a.first)>distance(b.first);});
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
    for(auto [p,gpu]:transparent){auto o=origin(p);place({double(o.x),double(o.y),double(o.z)},plain_);glBindVertexArray(gpu->vao);glDrawElements(GL_TRIANGLES,gpu->translucent,GL_UNSIGNED_INT,reinterpret_cast<void*>(static_cast<std::size_t>(gpu->count)*sizeof(std::uint32_t)));}
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);glBindVertexArray(0);glUseProgram(0);
    metrics_.gpu_bytes=terrain_texture_layers*32*32*4*4/3+mask.size()+std::size_t(scene_width_)*scene_height_*8;
    if(volume_blocks_)metrics_.gpu_bytes+=96*96*96+96*96*2;
    if(near_coverage_)metrics_.gpu_bytes+=std::size_t(scene_width_)*scene_height_*4;
    for(const auto& [p,m]:meshes_){(void)p;metrics_.gpu_bytes+=m.bytes;}for(const auto& [k,m]:landscape_){(void)k;metrics_.gpu_bytes+=m.bytes;}
    if(!check("terrain, sky, LOD and static ice draw")){if(!context_lost_)end_gpu_sample();return false;}
    glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,width,height);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);
    glUseProgram(blit_program_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,scene_color_);
    glBindVertexArray(sky_vao_);glDrawArrays(GL_TRIANGLES,0,3);glBindVertexArray(0);glDepthMask(GL_TRUE);
    if(!check("resolve terrain to native surface")){if(!context_lost_)end_gpu_sample();return false;}
    bool okay=hud_.draw(width,height,controls,target);if(hud_.lost())query_active_=false;else end_gpu_sample();
    // Actual loop submissions plus one sky, one resolve and the single HUD
    // batch; static ice and the optional volumetric pass are included.
    metrics_.draw_calls=metrics_.drawn+metrics_.lod_drawn+unsigned(transparent.size())+3+(volume_active_?1:0);
    if(measurements_)metrics_.render_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-renderStart).count();
    return okay&&check("asynchronous GPU diagnostics");
}
void VoxelRenderer::begin_gpu_sample(){
    query_active_=false;
    if(!measurements_||!queries_[0])return;
    if(query_pending_[query_slot_]){
        GLuint available=0;query_available_(queries_[query_slot_],GL_QUERY_RESULT_AVAILABLE_EXT,&available);
        if(!available)return; // Never block the renderer to obtain a measurement.
        GLuint64 nanoseconds=0;query_result_(queries_[query_slot_],GL_QUERY_RESULT_EXT,&nanoseconds);
        GLint disjoint=0;glGetIntegerv(GL_GPU_DISJOINT_EXT,&disjoint);
        metrics_.gpu_ms=disjoint?-1:double(nanoseconds)/1e6;
        if(disjoint)query_pending_.fill(false);else query_pending_[query_slot_]=false;
    }
    begin_query_(GL_TIME_ELAPSED_EXT,queries_[query_slot_]);query_active_=true;
}
void VoxelRenderer::end_gpu_sample(){
    if(!query_active_)return;
    end_query_(GL_TIME_ELAPSED_EXT);query_pending_[query_slot_]=true;query_slot_=(query_slot_+1)%queries_.size();query_active_=false;
}
void VoxelRenderer::release(bool valid) noexcept {
    volume_worker_.reset();volume_origin_.reset();volume_active_=false;
    const bool lost=context_lost_||hud_.lost();hud_.release(valid&&!lost);
    bool owned=program_||!meshes_.empty()||!landscape_.empty();
    if(valid&&!lost){
        end_gpu_sample();if(queries_[0]&&delete_queries_)delete_queries_(queries_.size(),queries_.data());
        for(auto& [p,m]:meshes_){(void)p;erase(m);}for(auto& [k,m]:landscape_){(void)k;erase(m);}
        for(GLuint t:{texture_,mask_,volume_blocks_,volume_heights_,near_coverage_})if(t)glDeleteTextures(1,&t);
        if(scene_fbo_)glDeleteFramebuffers(1,&scene_fbo_);if(scene_color_)glDeleteTextures(1,&scene_color_);if(scene_depth_)glDeleteRenderbuffers(1,&scene_depth_);
        for(GLuint p:{program_,masked_program_,sky_program_,blit_program_,volume_program_})if(p)glDeleteProgram(p);
        for(GLuint s:{vertex_shader_,fragment_shader_,masked_fragment_,sky_vertex_,sky_fragment_,blit_fragment_,volume_fragment_})if(s)glDeleteShader(s);
        if(sky_vao_)glDeleteVertexArrays(1,&sky_vao_);if(owned)check("terrain resource deletion");
    }
    if(owned)__android_log_print(ANDROID_LOG_INFO,"Ovirix","Terrain GL resources released: voxels=%zu lod=%zu current=%d",meshes_.size(),landscape_.size(),valid&&!lost);
    meshes_.clear();landscape_.clear();plan_.reset();planned_={2147483647,0,0};
    program_=masked_program_=masked_fragment_=vertex_shader_=fragment_shader_=texture_=mask_=sky_program_=sky_vertex_=sky_fragment_=sky_vao_=0;context_lost_=false;
    scene_fbo_=scene_color_=scene_depth_=blit_program_=blit_fragment_=0;scene_width_=scene_height_=0;
    volume_program_=volume_fragment_=volume_blocks_=volume_heights_=0;
    near_coverage_=0;
    queries_={};query_pending_={};query_slot_=0;query_active_=false;metrics_.gpu_ms=-1;
}
}
