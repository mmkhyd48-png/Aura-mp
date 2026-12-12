#pragma once
#include "aura/renderware.hpp"
namespace aura {
// Draw into the current OpenGL ES 3 surface. Caller owns EGL and presentation.
void draw_gl_preview(const rw::Mesh& mesh, const rw::Texture& texture, int width, int height);
}
