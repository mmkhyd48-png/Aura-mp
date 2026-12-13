#pragma once
#include "aura/mesh_preview.hpp"
namespace aura {
// Draw into the current OpenGL ES 3 surface. Caller owns EGL and presentation.
void draw_gl_preview(const PreviewScene& scene, int width, int height, bool persistent = false);
// Called on creation of a new gameplay EGL context, on its render thread.
void reset_gl_gameplay_context();
}
