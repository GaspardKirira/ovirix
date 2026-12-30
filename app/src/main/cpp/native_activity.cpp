#include <android/input.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/window.h>
#include <cstdio>
#include <android/native_activity.h>

#include "egl_graphics.hpp"
#include "world_stream.hpp"

#include <array>
#include <cstddef>
#include <new>
#include <span>
#include <chrono>
#include <sys/timerfd.h>
#include <unistd.h>
#include <cerrno>
#include <random>
#include <charconv>
#include <string>
#include <exception>
#include <optional>
#include <algorithm>

static_assert(__cplusplus >= 202002L, "Ovirix requires C++20");

namespace {

struct Application final {
    // Simulation, input and GL all run on the Android main looper.
    ovirix::WorldStream stream;
    ovirix::World& world=stream.world;
    bool diagnostics=true;
    int trace_hz=1;
    float measured_fps=0;
    unsigned diagnostic_frames=0;
    std::array<double,256> frame_intervals{};
    unsigned frame_interval_count=0;
    ovirix::Player player;
    ovirix::TouchControls controls;
    std::optional<ovirix::RayHit> target;
    AInputQueue* input_queue=nullptr;
    bool focused=false;
    int timer=-1;
    using Clock=std::chrono::steady_clock;
    Clock::time_point last_frame{},last_diagnostic{},last_player_log{};
    ovirix::EglGraphics graphics;
    ANativeWindow* window = nullptr;
    bool resumed = false;

    Application(std::uint64_t seed,int distance,bool diag,std::optional<ovirix::Vec3> requested,ovirix::Vec2 look,int trace):stream(seed,distance),diagnostics(diag){
        trace_hz=std::clamp(trace,1,10);stream.measurements=diag;
        bool accepted=false;
        if(requested){auto p=*requested;
            bool safe=std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<=10000000&&std::abs(p.z)<=10000000&&p.y>=1&&p.y<1533;
            if(safe){
                for(int y=int(std::floor(p.y+.0001));y<=int(std::floor(p.y+1.8-.0001));++y)
                for(int z=int(std::floor(p.z-.2999));z<=int(std::floor(p.z+.2999));++z)
                for(int x=int(std::floor(p.x-.2999));x<=int(std::floor(p.x+.2999));++x)
                    if(ovirix::material(stream.generator.sample({x,y,z})).solid)safe=false;
                if(!ovirix::material(stream.generator.sample({int(std::floor(p.x)),int(std::floor(p.y))-1,int(std::floor(p.z))})).solid)safe=false;
            }
            if(safe){player.position=p;accepted=true;}
            else __android_log_write(ANDROID_LOG_WARN,"Ovirix","Unsafe qualification start rejected; using safe generated spawn");
        }
        if(!accepted)player.position=stream.generator.safe_spawn();
        player.yaw=std::remainder(look.x,6.283185307F);player.pitch=std::clamp(look.y,-1.45F,1.45F);
        stream.bootstrap(player.position);
        if(diag)__android_log_print(ANDROID_LOG_INFO,"Ovirix","World bootstrap: chunks=%zu fingerprint=%llu",world.chunks.size(),static_cast<unsigned long long>(ovirix::world_fingerprint(world)));
        __android_log_print(ANDROID_LOG_INFO,"Ovirix","World: generator=%u seed=%llu distance=%d resident_limit=%zu spawn=%.3f,%.3f,%.3f",ovirix::WorldGenerator::version,static_cast<unsigned long long>(seed),stream.radius,stream.limit,player.position.x,player.position.y,player.position.z);
    }
    ~Application() { release_window(); }

    void stop_timer() noexcept {
        graphics.pause();
        if(timer>=0){ALooper_removeFd(ALooper_forThread(),timer);close(timer);timer=-1;}
        controls.cancel();player.reset_clock();
    }
    void start_timer(){
        if(!resumed||!focused||!window||!graphics.ready()||timer>=0)return;
        timer=timerfd_create(CLOCK_MONOTONIC,TFD_CLOEXEC|TFD_NONBLOCK);
        if(timer<0){__android_log_print(ANDROID_LOG_ERROR,"Ovirix","timerfd_create failed: %d",errno);return;}
        auto callback=[](int fd,int events,void* data)->int{
            auto* app=static_cast<Application*>(data);std::uint64_t expirations=0;
            if((events&ALOOPER_EVENT_INPUT)&&read(fd,&expirations,sizeof(expirations))==static_cast<ssize_t>(sizeof(expirations)))app->tick();
            return 1;
        };
        if(ALooper_addFd(ALooper_forThread(),timer,0,ALOOPER_EVENT_INPUT,callback,this)!=1){close(timer);timer=-1;__android_log_write(ANDROID_LOG_ERROR,"Ovirix","timer looper registration failed");return;}
        // Leave thermal headroom for sustained exploration on the reference
        // phone. Physics remains fixed at 120 Hz, independent of presentation.
        itimerspec spec{};spec.it_value.tv_nsec=31250000;spec.it_interval=spec.it_value;
        if(timerfd_settime(timer,0,&spec,nullptr)!=0){__android_log_write(ANDROID_LOG_ERROR,"Ovirix","timer arm failed");stop_timer();return;}
        last_frame=Clock::now();last_diagnostic=last_frame;diagnostic_frames=graphics.frames();frame_interval_count=0;
    }
    void tick(){
        if(!resumed||!focused||!window)return;
        auto now=Clock::now();double dt=std::chrono::duration<double>(now-last_frame).count();last_frame=now;
        if(diagnostics&&frame_interval_count<frame_intervals.size())frame_intervals[frame_interval_count++]=dt*1000;
        stream.update(player.position);
        auto input=controls.take();auto old_jumps=player.jumps,old_landings=player.landings;player.advance(world,input,dt);
        if(diagnostics&&(player.jumps!=old_jumps||player.landings!=old_landings))__android_log_print(ANDROID_LOG_INFO,"Ovirix","Physics event: jumps=%u landings=%u y=%.3f vy=%.3f grounded=%d",player.jumps,player.landings,player.position.y,player.velocity.y,player.grounded);
        target=ovirix::raycast(world,player.eye(),player.direction());
        if(diagnostics&&now-last_diagnostic>=std::chrono::seconds(1)){
            double interval=std::chrono::duration<double>(now-last_diagnostic).count();measured_fps=static_cast<float>((graphics.frames()-diagnostic_frames)/interval);
            diagnostic_frames=graphics.frames();last_diagnostic=now;
            const auto& metrics=graphics.metrics();auto center=stream.center();
            std::sort(frame_intervals.begin(),frame_intervals.begin()+frame_interval_count);
            double p95=frame_interval_count?frame_intervals[(frame_interval_count-1)*95/100]:0;
            double maximum=frame_interval_count?frame_intervals[frame_interval_count-1]:0;frame_interval_count=0;
            if(diagnostics)__android_log_print(ANDROID_LOG_INFO,"Ovirix","Perf: fps=%.2f frame_ms=%.3f tick_p95_ms=%.3f tick_max_ms=%.3f gen_ms=%.3f mesh_ms=%.3f upload_ms=%.3f resident=%zu limit=%zu gpu=%zu drawn=%u generated=%u unloaded=%u center=%d,%d uploads_total=%u presented_total=%u lod_nodes=%zu lod_pending=%zu lod_drawn=%u lod_ms=%.3f gpu_bytes=%zu cpu_pending=%zu lod_occluded=%u render_ms=%.3f gpu_ms=%.3f swap_ms=%.3f lod_masked=%u lod_near_level=%d draw_calls=%u volume_active=%d volume_gen_ms=%.3f volume_upload_ms=%.3f",measured_fps,dt*1000,p95,maximum,stream.generation_ms,metrics.mesh_ms,metrics.upload_ms,world.chunks.size(),stream.limit,metrics.resident,metrics.drawn,stream.generated,stream.unloaded,center.x,center.z,metrics.uploads,graphics.frames(),metrics.lod_nodes,metrics.lod_pending,metrics.lod_drawn,metrics.lod_ms,metrics.gpu_bytes,stream.pending(),metrics.lod_occluded,metrics.render_ms,metrics.gpu_ms,graphics.swap_ms(),metrics.lod_masked,metrics.lod_near_level,metrics.draw_calls,int(metrics.volume_active),metrics.volume_generation_ms,metrics.volume_upload_ms);
        }
        if(diagnostics&&now-last_player_log>=std::chrono::milliseconds(1000/trace_hz)){
            last_player_log=now;
            if(diagnostics)__android_log_print(ANDROID_LOG_INFO,"Ovirix","Player: pos=%.3f,%.3f,%.3f yaw=%.3f pitch=%.3f ground=%d jumps=%u landings=%u walls=%u steps=%u move=%.2f,%.2f run=%d",player.position.x,player.position.y,player.position.z,player.yaw,player.pitch,player.grounded,player.jumps,player.landings,player.wall_hits,player.steps,input.move.x,input.move.y,input.run);
            if(diagnostics&&target)__android_log_print(ANDROID_LOG_INFO,"Ovirix","Target: block=%d,%d,%d face=%d,%d,%d distance=%.2f",target->block.x,target->block.y,target->block.z,target->face.x,target->face.y,target->face.z,target->distance);
        }
        graphics.set_diagnostics(diagnostics,measured_fps);render("tick");
    }
    void release_window() noexcept {
        stop_timer();
        graphics.reset();
        if (window) {
            ANativeWindow_release(window);
            window = nullptr;
        }
    }

    void render(const char* reason) {
        if (!resumed || !window) {
            return;
        }
        if (!graphics.ready() && !graphics.initialize(window, world)) {
            stop_timer();
            return;
        }
        const auto result = graphics.draw(reason,world,player,controls,target.has_value());
        if (result == ovirix::DrawResult::presented) {
            start_timer();
            return;
        }
        if (result == ovirix::DrawResult::skipped) {
            stop_timer();
            return;
        }
        graphics.reset();
        // One bounded recovery attempt. A persistent failure waits for another
        // Android lifecycle/window event rather than entering a retry loop.
        if (result == ovirix::DrawResult::context_lost || result == ovirix::DrawResult::surface_lost) {
            __android_log_print(ANDROID_LOG_WARN, "Ovirix", "Recovering lost EGL %s",
                    result == ovirix::DrawResult::context_lost ? "context" : "surface");
            if (graphics.initialize(window, world)) {
                const auto retry = graphics.draw("recovery",world,player,controls,target.has_value());
                if (retry != ovirix::DrawResult::presented && retry != ovirix::DrawResult::skipped) {
                    graphics.reset();
                }
                if(retry==ovirix::DrawResult::presented){start_timer();return;}
            }
        }
        stop_timer();
    }
};

std::string intent_string(ANativeActivity* activity,const char* name){
    JNIEnv* env=activity->env;std::string result;
    jclass cls=env->GetObjectClass(activity->clazz);jmethodID method=env->GetMethodID(cls,"getIntent","()Landroid/content/Intent;");
    jobject intent=env->CallObjectMethod(activity->clazz,method);
    if(intent){jclass ic=env->GetObjectClass(intent);jmethodID getter=env->GetMethodID(ic,"getStringExtra","(Ljava/lang/String;)Ljava/lang/String;");jstring key=env->NewStringUTF(name);auto text=static_cast<jstring>(env->CallObjectMethod(intent,getter,key));
        if(text){const char* chars=env->GetStringUTFChars(text,nullptr);if(chars){result=chars;env->ReleaseStringUTFChars(text,chars);}env->DeleteLocalRef(text);}env->DeleteLocalRef(key);env->DeleteLocalRef(ic);env->DeleteLocalRef(intent);}
    env->DeleteLocalRef(cls);if(env->ExceptionCheck()){env->ExceptionClear();__android_log_write(ANDROID_LOG_WARN,"Ovirix","Launch extra read failed");}return result;
}
Application* application(ANativeActivity* activity) {
    return static_cast<Application*>(activity->instance);
}

constexpr int sum(std::span<const int> values) noexcept {
    int result = 0;
    for (const int value : values) {
        result += value;
    }
    return result;
}

consteval int proof_base() {
    constexpr std::array values{1, 2, 3};
    return sum(values);
}

void on_resume(ANativeActivity* activity) {
    __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Native application resumed");
    if (auto* app = application(activity)) {
        app->resumed = true;
        app->render("resume");app->start_timer();
    }
}

void on_pause(ANativeActivity* activity) {
    auto* app = application(activity);
    if (app) { app->resumed = false;app->stop_timer(); }
    __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Native application paused");
    if (app) {
        app->graphics.reset();
        __android_log_print(ANDROID_LOG_INFO, "Ovirix", "Graphics suspended: frames=%u", app->graphics.frames());
    }
}

void on_destroy(ANativeActivity* activity) {
    delete application(activity);
    activity->instance = nullptr;
    __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Native application destroyed");
}

void on_window_created(ANativeActivity* activity, ANativeWindow* window) {
    auto* app = application(activity);
    if (!app || !window) { return; }
    app->release_window();
    ANativeWindow_acquire(window);
    app->window = window;
    app->controls.resize(ANativeWindow_getWidth(window),ANativeWindow_getHeight(window));
    __android_log_print(ANDROID_LOG_INFO, "Ovirix", "Native window created: %dx%d",
            ANativeWindow_getWidth(window), ANativeWindow_getHeight(window));
    app->render("window created");app->start_timer();
}

void on_window_destroyed(ANativeActivity* activity, ANativeWindow* window) {
    if (auto* app = application(activity); app && app->window == window) {
        __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Native window destroyed");
        app->release_window();
    }
}

void on_window_resized(ANativeActivity* activity, ANativeWindow* window) {
    if (auto* app = application(activity); app && app->window == window) {
        __android_log_print(ANDROID_LOG_INFO, "Ovirix", "Native window resized: %dx%d",
                ANativeWindow_getWidth(window), ANativeWindow_getHeight(window));
        app->controls.resize(ANativeWindow_getWidth(window),ANativeWindow_getHeight(window));
        app->render("window resized");
    }
}

void on_window_redraw(ANativeActivity* activity, ANativeWindow* window) {
    if (auto* app = application(activity); app && app->window == window) {
        // Synchronous: presentation finishes before acknowledging redraw to Android.
        app->render("window redraw");
    }
}

void on_focus_changed(ANativeActivity* activity, int focused) {
    if(auto* app=application(activity)){
        app->focused=focused;
        if(focused){app->render("focus gained");app->start_timer();}
        else {app->stop_timer();__android_log_write(ANDROID_LOG_INFO,"Ovirix","Input reset on focus loss");}
    }
}

void on_content_changed(ANativeActivity* activity, const ARect*) {
    if (auto* app = application(activity)) { app->render("content rectangle changed"); }
}

void on_configuration_changed(ANativeActivity* activity) {
    __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Native configuration changed");
    if (auto* app = application(activity)) { app->render("configuration changed"); }
}

// NativeActivity delivers input to this queue. Drain it on the Android main
// looper so touches and Back cannot leave input waiting for acknowledgement.
int on_input(int, int, void* data) {
    auto* activity=static_cast<ANativeActivity*>(data);auto* app=application(activity);
    if(!app||!app->input_queue)return 1;
    auto* queue=app->input_queue;AInputEvent* event=nullptr;
    while(AInputQueue_getEvent(queue,&event)>=0){
        if(AInputQueue_preDispatchEvent(queue,event))continue;
        int handled=0;
        if(AInputEvent_getType(event)==AINPUT_EVENT_TYPE_MOTION){
            auto action=AMotionEvent_getAction(event);auto masked=action&AMOTION_EVENT_ACTION_MASK;
            auto index=static_cast<std::size_t>((action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
            auto count=AMotionEvent_getPointerCount(event);
            if(masked==AMOTION_EVENT_ACTION_DOWN||masked==AMOTION_EVENT_ACTION_POINTER_DOWN){
                if(index<count){int id=AMotionEvent_getPointerId(event,index);float x=AMotionEvent_getX(event,index),y=AMotionEvent_getY(event,index);app->controls.down(id,x,y);__android_log_print(ANDROID_LOG_INFO,"Ovirix","Touch down: id=%d pointers=%zu x=%.1f y=%.1f",id,count,x,y);}
            }else if(masked==AMOTION_EVENT_ACTION_MOVE){
                for(std::size_t i=0;i<count;++i)app->controls.move(AMotionEvent_getPointerId(event,i),AMotionEvent_getX(event,i),AMotionEvent_getY(event,i));
            }else if(masked==AMOTION_EVENT_ACTION_UP||masked==AMOTION_EVENT_ACTION_POINTER_UP){if(index<count)app->controls.up(AMotionEvent_getPointerId(event,index));}
            else if(masked==AMOTION_EVENT_ACTION_CANCEL){app->controls.cancel();__android_log_write(ANDROID_LOG_INFO,"Ovirix","Touch cancelled");}
            handled=1;
        }
        AInputQueue_finishEvent(queue,event,handled);
    }
    return 1;
}
void on_input_created(ANativeActivity* activity,AInputQueue* queue){
    if(auto* app=application(activity))app->input_queue=queue;
    AInputQueue_attachLooper(queue,ALooper_forThread(),0,on_input,activity);
}
void on_input_destroyed(ANativeActivity* activity,AInputQueue* queue){
    AInputQueue_detachLooper(queue);
    if(auto* app=application(activity)){app->input_queue=nullptr;app->controls.cancel();}
}

} // namespace

extern "C" JNIEXPORT void ANativeActivity_onCreate(
        ANativeActivity* activity, void*, std::size_t) {
    std::uint64_t seed=0;
    try{std::random_device random;seed=(static_cast<std::uint64_t>(random())<<32)^random();}catch(const std::exception&){seed=static_cast<std::uint64_t>(Application::Clock::now().time_since_epoch().count());}
    auto known=intent_string(activity,"ovirix.seed");if(!known.empty()){auto [end,error]=std::from_chars(known.data(),known.data()+known.size(),seed);if(error!=std::errc{}||end!=known.data()+known.size())__android_log_write(ANDROID_LOG_WARN,"Ovirix","Invalid seed; use an unsigned integer");}
    int distance=2;auto distance_text=intent_string(activity,"ovirix.distance");if(!distance_text.empty())std::from_chars(distance_text.data(),distance_text.data()+distance_text.size(),distance);
    bool diagnostics=intent_string(activity,"ovirix.diagnostics")!="0";
    std::optional<ovirix::Vec3> requested;auto pos=intent_string(activity,"ovirix.position");char tail=0;
    if(!pos.empty()){ovirix::Vec3 p;if(std::sscanf(pos.c_str(),"%lf,%lf,%lf%c",&p.x,&p.y,&p.z,&tail)==3)requested=p;}
    ovirix::Vec2 look;auto facing=intent_string(activity,"ovirix.look");
    if(!facing.empty()&&std::sscanf(facing.c_str(),"%f,%f%c",&look.x,&look.y,&tail)!=2)look={};
    if(!std::isfinite(look.x)||!std::isfinite(look.y))look={};
    int trace=1;auto traceText=intent_string(activity,"ovirix.trace_hz");if(!traceText.empty())std::from_chars(traceText.data(),traceText.data()+traceText.size(),trace);
    // Scoped to this game window; no global timeout or phone setting is changed.
    ANativeActivity_setWindowFlags(activity,AWINDOW_FLAG_KEEP_SCREEN_ON,0);
    try{activity->instance = new (std::nothrow) Application(seed,distance,diagnostics,requested,look,trace);}catch(const std::exception& error){__android_log_print(ANDROID_LOG_ERROR,"Ovirix","World initialization failed: %s",error.what());ANativeActivity_finish(activity);return;}
    if (!activity->instance) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "Application allocation failed");
        ANativeActivity_finish(activity);
        return;
    }
    activity->callbacks->onResume = on_resume;
    activity->callbacks->onPause = on_pause;
    activity->callbacks->onDestroy = on_destroy;
    activity->callbacks->onInputQueueCreated = on_input_created;
    activity->callbacks->onInputQueueDestroyed = on_input_destroyed;
    activity->callbacks->onNativeWindowCreated = on_window_created;
    activity->callbacks->onNativeWindowDestroyed = on_window_destroyed;
    activity->callbacks->onNativeWindowResized = on_window_resized;
    activity->callbacks->onNativeWindowRedrawNeeded = on_window_redraw;
    activity->callbacks->onWindowFocusChanged = on_focus_changed;
    activity->callbacks->onContentRectChanged = on_content_changed;
    activity->callbacks->onConfigurationChanged = on_configuration_changed;

    __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Native application started");

    // sdkVersion comes from the device at runtime; the span calculation cannot
    // be replaced by a fixed compile-time proof alone.
    const std::array values{activity->sdkVersion, 1, 2, 3};
    const int result = sum(values);
    const int expected = activity->sdkVersion + proof_base();
    __android_log_print(result == expected ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR,
            "Ovirix", "C++20 proof: __cplusplus=%ld; sdk=%d; span_sum=%d; "
            "expected=%d; consteval_base=%d; %s",
            static_cast<long>(__cplusplus), activity->sdkVersion, result,
            expected, proof_base(), result == expected ? "PASS" : "FAIL");
}
