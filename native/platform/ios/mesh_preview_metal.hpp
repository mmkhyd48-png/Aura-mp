#pragma once
#import <MetalKit/MetalKit.h>
#include "aura/renderware.hpp"

namespace aura {
// Creates an on-demand MetalKit view for a mesh and caller-selected texture.
MTKView* make_metal_preview(const rw::Mesh& mesh, const rw::Texture& texture, NSError** error);
}
