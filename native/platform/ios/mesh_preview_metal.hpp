#pragma once
#import <MetalKit/MetalKit.h>
#include "aura/mesh_preview.hpp"
#include "aura/samp_connection.hpp"
#include <TargetConditionals.h>
#include <memory>
#include <array>

namespace aura {
class GameplaySession;
MTKView* make_metal_gameplay(std::unique_ptr<GameplaySession> game, NSError** error);
#if TARGET_OS_IOS
void configure_metal_multiplayer(MTKView* view, SampEndpoint endpoint, std::string nickname);
struct MtaCompanionSnapshot;
MTKView* make_metal_companion(std::unique_ptr<GameplaySession> game, NSError** error);
bool apply_metal_companion(MTKView* view, const MtaCompanionSnapshot& snapshot);
bool sample_metal_companion(MTKView* view, std::array<double,2>& direction);
#endif
// Creates an on-demand MetalKit view for a prepared scene and its bound textures.
MTKView* make_metal_preview(const PreviewScene& scene, NSError** error);
}
