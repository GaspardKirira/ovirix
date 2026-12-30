#include "egl_graphics.hpp"

#include <android/log.h>
#include <string_view>
#include <chrono>

namespace ovirix {

EGLint EglGraphics::report_egl(const char* operation) {
    const EGLint error = eglGetError();
    context_lost_ = context_lost_ || error == EGL_CONTEXT_LOST;
    __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "EGL error: %s: 0x%04x", operation, error);
    return error;
}

bool EglGraphics::fail_egl(const char* operation) {
    report_egl(operation);
    reset();
    return false;
}

bool EglGraphics::initialize(ANativeWindow* window, const World& world) {
    reset();
    if (!window) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "Cannot initialize EGL without a native window");
        return false;
    }
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY) { return fail_egl("eglGetDisplay"); }
    EGLint major = 0;
    EGLint minor = 0;
    if (eglInitialize(display_, &major, &minor) != EGL_TRUE) { return fail_egl("eglInitialize"); }
    initialized_ = true;
    const char* version = eglQueryString(display_, EGL_VERSION);
    if (!version) { return fail_egl("eglQueryString(EGL_VERSION)"); }
    __android_log_print(ANDROID_LOG_INFO, "Ovirix", "EGL version: %d.%d (%s)", major, minor, version);
    if (eglBindAPI(EGL_OPENGL_ES_API) != EGL_TRUE) { return fail_egl("eglBindAPI"); }

    constexpr EGLint attributes[]{
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 0,
        EGL_NONE,
    };
    EGLConfig config = nullptr;
    EGLint count = 0;
    if (eglChooseConfig(display_, attributes, &config, 1, &count) != EGL_TRUE) {
        return fail_egl("eglChooseConfig");
    }
    if (count == 0) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "No EGL window configuration supporting OpenGL ES 3");
        reset();
        return false;
    }
    EGLint format = 0;
    if (eglGetConfigAttrib(display_, config, EGL_NATIVE_VISUAL_ID, &format) != EGL_TRUE) {
        return fail_egl("eglGetConfigAttrib(EGL_NATIVE_VISUAL_ID)");
    }
    const int geometry_result = ANativeWindow_setBuffersGeometry(window, 0, 0, format);
    if (geometry_result != 0) {
        __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "ANativeWindow_setBuffersGeometry failed: %d", geometry_result);
        reset();
        return false;
    }
    constexpr EGLint context_attributes[]{EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, context_attributes);
    if (context_ == EGL_NO_CONTEXT) { return fail_egl("eglCreateContext(ES3)"); }
    surface_ = eglCreateWindowSurface(display_, config, window, nullptr);
    if (surface_ == EGL_NO_SURFACE) { return fail_egl("eglCreateWindowSurface"); }
    if (eglMakeCurrent(display_, surface_, surface_, context_) != EGL_TRUE) {
        return fail_egl("eglMakeCurrent");
    }
    if (eglSwapInterval(display_, 1) != EGL_TRUE) { return fail_egl("eglSwapInterval(1)"); }
    EGLint client_version = 0;
    if (eglQueryContext(display_, context_, EGL_CONTEXT_CLIENT_VERSION, &client_version) != EGL_TRUE) {
        return fail_egl("eglQueryContext(EGL_CONTEXT_CLIENT_VERSION)");
    }
    if (client_version < 3 || !capabilities() || !renderer_.create(world)) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "Graphics initialization failed");
        reset();
        return false;
    }
    ++generation_;
    __android_log_print(ANDROID_LOG_INFO, "Ovirix",
            "EGL context/surface created: generation=%u; client_version=%d", generation_, client_version);
    return true;
}

bool EglGraphics::capabilities() {
    constexpr GLenum names[]{GL_VENDOR, GL_RENDERER, GL_VERSION, GL_SHADING_LANGUAGE_VERSION};
    constexpr const char* labels[]{"GL_VENDOR", "GL_RENDERER", "GL_VERSION", "GL_SHADING_LANGUAGE_VERSION"};
    for (unsigned i = 0; i < 4; ++i) {
        const auto* value = glGetString(names[i]);
        if (!value) {
            const GLenum error = glGetError();
            context_lost_ = context_lost_ || error == 0x0507;
            __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "OpenGL capability query failed: %s: 0x%04x", labels[i], error);
            return false;
        }
        __android_log_print(ANDROID_LOG_INFO, "Ovirix", "%s: %s", labels[i], value);
    }
    GLint major = 0;
    GLint minor = 0;
    GLint max_texture = 0;
    GLint max_attributes = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture);
    glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &max_attributes);
    const GLenum error = glGetError();
    if (error != GL_NO_ERROR || major < 3 || max_texture <= 0 || max_attributes < 2) {
        context_lost_ = context_lost_ || error == 0x0507;
        __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "OpenGL capability validation failed: version=%d.%d error=0x%04x", major, minor, error);
        return false;
    }
    __android_log_print(ANDROID_LOG_INFO, "Ovirix", "GL_MAX_TEXTURE_SIZE: %d", max_texture);
    __android_log_print(ANDROID_LOG_INFO, "Ovirix", "GL_MAX_VERTEX_ATTRIBS: %d", max_attributes);
    __android_log_print(ANDROID_LOG_INFO, "Ovirix", "OpenGL ES context active: %d.%d (requested ES 3.0)", major, minor);
    return true;
}

DrawResult EglGraphics::draw(const char* reason,const World& world,const Player& player,const TouchControls& controls,bool target) {
    if (!ready() || context_lost_ || eglGetCurrentContext() != context_) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "Draw rejected: no valid current EGL context/surface");
        return DrawResult::failed;
    }
    EGLint width = 0;
    EGLint height = 0;
    if (eglQuerySurface(display_, surface_, EGL_WIDTH, &width) != EGL_TRUE ||
            eglQuerySurface(display_, surface_, EGL_HEIGHT, &height) != EGL_TRUE) {
        const EGLint error = report_egl("eglQuerySurface(dimensions)");
        return error == EGL_CONTEXT_LOST ? DrawResult::context_lost :
                error == EGL_BAD_SURFACE ? DrawResult::surface_lost : DrawResult::failed;
    }
    if (width <= 0 || height <= 0) {
        __android_log_write(ANDROID_LOG_INFO, "Ovirix", "Frame skipped: zero-sized surface");
        return DrawResult::skipped;
    }
    if (width != width_ || height != height_) {
        width_ = width;
        height_ = height;
        __android_log_print(ANDROID_LOG_INFO, "Ovirix", "Render surface dimensions: %dx%d", width_, height_);
    }
    if (!renderer_.draw(width, height,world,player,controls,target)) {
        if(renderer_.context_lost()){context_lost_=true;return DrawResult::context_lost;}
        return DrawResult::failed;
    }
    const auto swap_start=std::chrono::steady_clock::now();
    if (eglSwapBuffers(display_, surface_) != EGL_TRUE) {
        const EGLint error = report_egl("eglSwapBuffers");
        return error == EGL_CONTEXT_LOST ? DrawResult::context_lost :
                error == EGL_BAD_SURFACE || error == EGL_BAD_NATIVE_WINDOW ? DrawResult::surface_lost : DrawResult::failed;
    }
    swap_ms_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-swap_start).count();
    ++frames_;
    if(frames_%60==0 || std::string_view(reason)!="tick") __android_log_print(ANDROID_LOG_INFO, "Ovirix", "Frame presented: generation=%u; frame=%u; %dx%d; reason=%s",
            generation_, frames_, width, height, reason);
    return DrawResult::presented;
}

void EglGraphics::reset() noexcept {
    const bool owned = display_ != EGL_NO_DISPLAY;
    const bool current = context_ != EGL_NO_CONTEXT && eglGetCurrentContext() == context_;
    renderer_.release(current && !context_lost_);
    if (display_ != EGL_NO_DISPLAY) {
        if (current && eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT) != EGL_TRUE) {
            report_egl("eglMakeCurrent(unbind)");
        }
        if (surface_ != EGL_NO_SURFACE && eglDestroySurface(display_, surface_) != EGL_TRUE) {
            report_egl("eglDestroySurface");
        }
        if (context_ != EGL_NO_CONTEXT && eglDestroyContext(display_, context_) != EGL_TRUE) {
            report_egl("eglDestroyContext");
        }
        if (initialized_ && eglTerminate(display_) != EGL_TRUE) { report_egl("eglTerminate"); }
        if (eglReleaseThread() != EGL_TRUE) { report_egl("eglReleaseThread"); }
    }
    display_ = EGL_NO_DISPLAY;
    surface_ = EGL_NO_SURFACE;
    context_ = EGL_NO_CONTEXT;
    initialized_ = false;
    context_lost_ = false;
    width_ = height_ = 0;
    if (owned) {
        __android_log_print(ANDROID_LOG_INFO, "Ovirix", "EGL resources released: generation=%u; frames=%u", generation_, frames_);
    }
}

} // namespace ovirix
