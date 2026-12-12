#pragma once
#include "aura/renderware.hpp"

namespace aura {
// Packed x, y, u, v floats for a flat, aspect-fitted inspection view.
std::vector<float> preview_vertices(const rw::Mesh& mesh, double aspect);
bool valid_preview_texture(const rw::Texture& texture);
}
