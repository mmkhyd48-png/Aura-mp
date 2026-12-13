#pragma once
#import <MetalKit/MetalKit.h>
#include "aura/mesh_preview.hpp"

namespace aura {
// Creates an on-demand MetalKit view for a prepared scene and its bound textures.
MTKView* make_metal_preview(const PreviewScene& scene, NSError** error);
}
