#pragma once

#include "voxel_renderer.hpp"

#include <EGL/egl.h>
#include <android/native_window.h>

namespace ovirix {

enum class DrawResult { presented, skipped, failed, context_lost, surface_lost };

// Main-thread-only owner. Its destructor also handles partially initialized EGL.
class EglGraphics final {
public:
    EglGraphics() = default;
    ~EglGraphics() { reset(); }
    EglGraphics(const EglGraphics&) = delete;
    EglGraphics& operator=(const EglGraphics&) = delete;

    bool initialize(ANativeWindow* window, const World& world);
    DrawResult draw(const char* reason,const World&,const Player&,const TouchControls&,bool target);
    void reset() noexcept;
    [[nodiscard]] bool ready() const noexcept {
        return context_ != EGL_NO_CONTEXT && surface_ != EGL_NO_SURFACE;
    }
    void set_diagnostics(bool enabled,float fps){renderer_.set_diagnostics(enabled,fps);}
    void pause(){renderer_.pause();}
    const VoxelRenderer::Metrics& metrics() const {return renderer_.metrics();}
    [[nodiscard]] unsigned frames() const noexcept { return frames_; }
    [[nodiscard]] double swap_ms() const noexcept { return swap_ms_; }

private:
    EGLint report_egl(const char* operation);
    bool fail_egl(const char* operation);
    bool capabilities();

    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE;
    bool initialized_ = false;
    bool context_lost_ = false;
    int width_ = 0;
    int height_ = 0;
    unsigned generation_ = 0;
    unsigned frames_ = 0;
    double swap_ms_ = 0;
    VoxelRenderer renderer_;
};

} // namespace ovirix
