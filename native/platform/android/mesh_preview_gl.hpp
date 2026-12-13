#pragma once
#include "aura/mesh_preview.hpp"
namespace aura {
// Draw into the current OpenGL ES 3 surface. Caller owns EGL and presentation.
void draw_gl_preview(const PreviewScene& scene, int width, int height);
}
