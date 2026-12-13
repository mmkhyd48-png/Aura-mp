#include "mesh_preview_gl.hpp"
#include "aura/mesh_preview.hpp"

#include <GLES3/gl3.h>
#include <stdexcept>

namespace aura {
namespace {
GLuint shader(GLenum kind, const char* source) {
    const auto result = glCreateShader(kind);
    glShaderSource(result, 1, &source, nullptr);
    glCompileShader(result);
    GLint ok = GL_FALSE;
    glGetShaderiv(result, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(result);
        throw std::runtime_error("Preview shader compilation failed");
    }
    return result;
}

struct FrameResources {
    GLuint program = 0, vertex = 0, fragment = 0, vao = 0, buffer = 0, texture = 0;
    ~FrameResources() {
        glUseProgram(0);
        glDeleteProgram(program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &buffer);
        glDeleteTextures(1, &texture);
    }
};
}  // namespace

void draw_gl_preview(const PreviewScene& scene, int width, int height) {
    if (!glGetString(GL_VERSION) || width <= 0 || height <= 0) {
        throw std::runtime_error("Preview requires a current GLES surface and RGBA8 texture");
    }
    FrameResources resources;
    resources.vertex = shader(GL_VERTEX_SHADER, R"(#version 300 es
layout(location=0) in vec4 point;
out vec2 uv;
void main() { uv = point.zw; gl_Position = vec4(point.xy, 0.0, 1.0); }
)");
    resources.fragment = shader(GL_FRAGMENT_SHADER, R"(#version 300 es
precision mediump float;
in vec2 uv;
uniform sampler2D atlas;
out vec4 color;
void main() { color = texture(atlas, uv); }
)");
    resources.program = glCreateProgram();
    glAttachShader(resources.program, resources.vertex);
    glAttachShader(resources.program, resources.fragment);
    glLinkProgram(resources.program);
    GLint ok = GL_FALSE;
    glGetProgramiv(resources.program, GL_LINK_STATUS, &ok);
    if (!ok) throw std::runtime_error("Preview program link failed");

    glGenVertexArrays(1, &resources.vao);
    glBindVertexArray(resources.vao);
    glGenBuffers(1, &resources.buffer);
    glBindBuffer(GL_ARRAY_BUFFER, resources.buffer);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);

    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &resources.texture);
    glBindTexture(GL_TEXTURE_2D, resources.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glUseProgram(resources.program);
    glUniform1i(glGetUniformLocation(resources.program, "atlas"), 0);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(0.06f, 0.04f, 0.09f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    for (const auto& batch : scene.batches) {
        const auto& texture = scene.textures.at(batch.texture);
        const auto vertices = fit_preview_batch(batch, double(width) / height);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texture.width, texture.height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, texture.rgba.data());
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 4));
    }
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Preview GLES draw failed");
}
}  // namespace aura
