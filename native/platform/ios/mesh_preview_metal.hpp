#pragma once
#import <MetalKit/MetalKit.h>
#include "aura/mesh_preview.hpp"
#include <memory>

namespace aura {
class GameplaySession;
MTKView* make_metal_gameplay(std::unique_ptr<GameplaySession> game, NSError** error);
// Creates an on-demand MetalKit view for a prepared scene and its bound textures.
MTKView* make_metal_preview(const PreviewScene& scene, NSError** error);
}
