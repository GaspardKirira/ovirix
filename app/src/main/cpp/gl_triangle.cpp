#include "gl_triangle.hpp"

#include <android/log.h>
#include <array>
#include <cstddef>

namespace ovirix {
namespace {

constexpr char vertex_source[] = R"glsl(#version 300 es
layout(location = 0) in vec2 position;
layout(location = 1) in vec3 color;
out vec3 vertex_color;
void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    vertex_color = color;
}
)glsl";

constexpr char fragment_source[] = R"glsl(#version 300 es
precision mediump float;
in vec3 vertex_color;
out vec4 fragment_color;
void main() {
    fragment_color = vec4(vertex_color, 1.0);
}
)glsl";

struct Vertex {
    GLfloat position[2];
    GLfloat color[3];
};

constexpr std::array<Vertex, 3> vertices{{
    {{-0.60F, -0.60F}, {1.0F, 0.0F, 0.0F}},
    {{ 0.60F, -0.60F}, {0.0F, 1.0F, 0.0F}},
    {{ 0.00F,  0.60F}, {0.0F, 0.0F, 1.0F}},
}};

} // namespace

bool GlTriangle::check(const char* operation) {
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

bool GlTriangle::compile(GLenum type, const char* source, GLuint& shader) {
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

bool GlTriangle::create() {
    context_lost_ = false;
    if (!compile(GL_VERTEX_SHADER, vertex_source, vertex_shader_) ||
            !compile(GL_FRAGMENT_SHADER, fragment_source, fragment_shader_)) {
        return false;
    }

    program_ = glCreateProgram();
    if (!check("glCreateProgram") || program_ == 0) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "Program allocation failed");
        return false;
    }
    glAttachShader(program_, vertex_shader_);
    glAttachShader(program_, fragment_shader_);
    glLinkProgram(program_);
    GLint linked = GL_FALSE;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (!check("program link/status") || linked != GL_TRUE) {
        if (!context_lost_) {
            std::array<GLchar, 2048> log{};
            glGetProgramInfoLog(program_, static_cast<GLsizei>(log.size()), nullptr, log.data());
            check("glGetProgramInfoLog");
            __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "Shader program link failed: %s", log.data());
        }
        return false;
    }

    glGenVertexArrays(1, &vao_);
    if (!check("glGenVertexArrays") || vao_ == 0) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "VAO allocation failed");
        return false;
    }
    glGenBuffers(1, &vbo_);
    if (!check("glGenBuffers") || vbo_ == 0) {
        __android_log_write(ANDROID_LOG_ERROR, "Ovirix", "VBO allocation failed");
        return false;
    }
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(vertices)), vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
            reinterpret_cast<const void*>(offsetof(Vertex, color)));
    glEnableVertexAttribArray(1);
    if (!check("VBO/VAO configuration")) {
        return false;
    }

    glValidateProgram(program_);
    GLint validated = GL_FALSE;
    glGetProgramiv(program_, GL_VALIDATE_STATUS, &validated);
    if (!check("program validation/status") || validated != GL_TRUE) {
        if (!context_lost_) {
            std::array<GLchar, 2048> log{};
            glGetProgramInfoLog(program_, static_cast<GLsizei>(log.size()), nullptr, log.data());
            check("validation info log");
            __android_log_print(ANDROID_LOG_ERROR, "Ovirix", "Shader program validation failed: %s", log.data());
        }
        return false;
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    if (!check("unbind VBO/VAO")) {
        return false;
    }
    __android_log_print(ANDROID_LOG_INFO, "Ovirix",
            "Shader program linked and validated; VBO=%u; VAO=%u", vbo_, vao_);
    return true;
}

bool GlTriangle::draw(int width, int height) {
    glViewport(0, 0, width, height);
    glClearColor(0.025F, 0.035F, 0.055F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(program_);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glUseProgram(0);
    return check("viewport/clear/draw triangle");
}

void GlTriangle::release(bool context_valid) noexcept {
    const bool owned = program_ || vertex_shader_ || fragment_shader_ || vbo_ || vao_;
    if (context_valid && !context_lost_) {
        if (vao_) { glDeleteVertexArrays(1, &vao_); }
        if (vbo_) { glDeleteBuffers(1, &vbo_); }
        if (program_) { glDeleteProgram(program_); }
        if (vertex_shader_) { glDeleteShader(vertex_shader_); }
        if (fragment_shader_) { glDeleteShader(fragment_shader_); }
        if (owned) { check("delete triangle resources"); }
    }
    if (owned) {
        __android_log_print(ANDROID_LOG_INFO, "Ovirix", "GL resources %s",
                context_valid && !context_lost_ ? "released with current context" :
                "abandoned after context loss; reclaimed by EGL context destruction");
    }
    program_ = vertex_shader_ = fragment_shader_ = vbo_ = vao_ = 0;
    context_lost_ = false;
}

} // namespace ovirix
