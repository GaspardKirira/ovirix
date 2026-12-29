#pragma once

#include <GLES3/gl3.h>

namespace ovirix {

// Owned by EglGraphics. All operations except abandon require its current context.
class GlTriangle final {
public:
    GlTriangle() = default;
    GlTriangle(const GlTriangle&) = delete;
    GlTriangle& operator=(const GlTriangle&) = delete;

    bool create();
    bool draw(int width, int height);
    void release(bool context_valid) noexcept;
    [[nodiscard]] bool context_lost() const noexcept { return context_lost_; }

private:
    bool check(const char* operation);
    bool compile(GLenum type, const char* source, GLuint& shader);

    GLuint program_ = 0;
    GLuint vertex_shader_ = 0;
    GLuint fragment_shader_ = 0;
    GLuint vbo_ = 0;
    GLuint vao_ = 0;
    bool context_lost_ = false;
};

} // namespace ovirix
