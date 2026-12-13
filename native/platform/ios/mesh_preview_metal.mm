#import "mesh_preview_metal.hpp"
#include "aura/mesh_preview.hpp"
#include <exception>
#include <memory>
#include <chrono>
#include "aura/gameplay_session.hpp"

@interface AuraMeshPreviewView : MTKView <MTKViewDelegate> {
    std::unique_ptr<aura::GameplaySession> _game;
    std::chrono::steady_clock::time_point _last;
    std::vector<aura::PreviewBatch> _batches;
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _pipeline;
    id<MTLDepthStencilState> _depth;
    NSMutableArray<id<MTLTexture>>* _textures;
}
- (instancetype)initWithScene:(const aura::PreviewScene&)scene
                       error:(NSError**)error;
- (BOOL)replaceScene:(const aura::PreviewScene&)scene error:(NSError**)error;
- (void)attachGame:(std::unique_ptr<aura::GameplaySession>)game;
@end

static void previewError(NSError** error, NSString* message) {
    if (error) *error = [NSError errorWithDomain:@"com.auramp.mesh-preview"
                                          code:1
                                      userInfo:@{NSLocalizedDescriptionKey: message}];
}

@implementation AuraMeshPreviewView
- (instancetype)initWithScene:(const aura::PreviewScene&)scene
                       error:(NSError**)error {
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device) {
        previewError(error, @"Preview requires Metal and a valid RGBA8 texture.");
        return nil;
    }
    self = [super initWithFrame:CGRectZero device:device];
    if (!self) return nil;
    self.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    self.depthStencilPixelFormat = MTLPixelFormatDepth32Float;
    self.clearDepth = 1;
    self.clearColor = MTLClearColorMake(0.06, 0.04, 0.09, 1);
    self.paused = YES;
    self.enableSetNeedsDisplay = YES;
    _batches = scene.batches;
    _queue = [device newCommandQueue];
    if (!_queue) {
        previewError(error, @"Metal command queue creation failed.");
        return nil;
    }
    id<MTLLibrary> library = [device newLibraryWithSource:
        @"#include <metal_stdlib>\n"
         "using namespace metal;\n"
         "struct Output { float4 position [[position]]; float2 uv; float light; };\n"
         "vertex Output preview_vertex(uint i [[vertex_id]], const device float4* vertices [[buffer(0)]]) {\n"
         "  float4 v = vertices[i*2]; float4 a = vertices[i*2+1]; return {float4(v.xy, (v.z+v.w)*0.5, v.w), a.xy, a.z};\n"
         "}\n"
         "fragment float4 preview_fragment(Output input [[stage_in]], texture2d<float> atlas [[texture(0)]]) {\n"
         "  constexpr sampler s(coord::normalized, address::repeat, filter::linear);\n"
         "  return atlas.sample(s, input.uv) * float4(float3(input.light), 1.0);\n"
         "}\n"
        options:nil error:error];
    if (!library) return nil;
    MTLRenderPipelineDescriptor* pipeline = [MTLRenderPipelineDescriptor new];
    pipeline.vertexFunction = [library newFunctionWithName:@"preview_vertex"];
    pipeline.fragmentFunction = [library newFunctionWithName:@"preview_fragment"];
    pipeline.colorAttachments[0].pixelFormat = self.colorPixelFormat;
    pipeline.depthAttachmentPixelFormat = self.depthStencilPixelFormat;
    _pipeline = [device newRenderPipelineStateWithDescriptor:pipeline error:error];
    if (!_pipeline) return nil;

    MTLDepthStencilDescriptor* depth = [MTLDepthStencilDescriptor new];
    depth.depthCompareFunction = MTLCompareFunctionLess;
    depth.depthWriteEnabled = YES;
    _depth = [device newDepthStencilStateWithDescriptor:depth];
    if (!_depth) {
        previewError(error, @"Metal depth state creation failed.");
        return nil;
    }

    if (![self replaceScene:scene error:error]) return nil;
    self.delegate = self;
    return self;
}

- (BOOL)replaceScene:(const aura::PreviewScene&)scene error:(NSError**)error {
    id<MTLDevice> device = self.device;
    NSMutableArray<id<MTLTexture>>* textures = [NSMutableArray array];
    for (const auto& texture : scene.textures) {
        MTLTextureDescriptor* descriptor = [MTLTextureDescriptor
            texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
            width:texture.width height:texture.height mipmapped:NO];
        descriptor.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> metalTexture = [device newTextureWithDescriptor:descriptor];
        if (!metalTexture) {
            previewError(error, @"Metal texture allocation failed.");
            return NO;
        }
        [metalTexture replaceRegion:MTLRegionMake2D(0, 0, texture.width, texture.height) mipmapLevel:0
                      withBytes:texture.rgba.data() bytesPerRow:NSUInteger(texture.width) * 4];
        [textures addObject:metalTexture];
    }
    _textures = textures;
    _batches = scene.batches;
    return YES;
}

- (void)attachGame:(std::unique_ptr<aura::GameplaySession>)game {
    _game = std::move(game);
    _last = std::chrono::steady_clock::now();
    self.enableSetNeedsDisplay = NO;
    self.preferredFramesPerSecond = 30;
    self.paused = NO;
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size {
    (void)view;
    (void)size;

}

- (void)drawInMTKView:(MTKView*)view {
    if (_game) {
        try {
            auto now = std::chrono::steady_clock::now();
            _game->tick(std::chrono::duration<double>(now - _last).count());
            _last = now;
            NSError* error = nil;
            if (![self replaceScene:_game->frame() error:&error]) {
                NSLog(@"Aura gameplay: %@", error);
                self.paused = YES;
                return;
            }
        } catch (const std::exception& e) {
            NSLog(@"Aura gameplay: %s", e.what());
            self.paused = YES;
            return;
        }
    }
    const CGSize size = view.drawableSize;
    if (size.width <= 0 || size.height <= 0) return;
    MTLRenderPassDescriptor* pass = view.currentRenderPassDescriptor;
    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!pass || !drawable) return;
    id<MTLCommandBuffer> commands = [_queue commandBuffer];
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) return;
    [encoder setRenderPipelineState:_pipeline];
    [encoder setDepthStencilState:_depth];
    for (const auto& batch : _batches) {
        const auto vertices = aura::fit_preview_batch(batch, size.width / size.height);
        id<MTLBuffer> buffer = [view.device newBufferWithBytes:vertices.data()
            length:vertices.size() * sizeof(float) options:MTLResourceStorageModeShared];
        if (!buffer) continue;
        [encoder setVertexBuffer:buffer offset:0 atIndex:0];
        [encoder setFragmentTexture:_textures[batch.texture] atIndex:0];
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:vertices.size() / aura::preview_vertex_floats];
    }
    [encoder endEncoding];
    [commands presentDrawable:drawable];
    [commands commit];
}
@end

MTKView* aura::make_metal_preview(const PreviewScene& scene, NSError** error) {
    return [[AuraMeshPreviewView alloc] initWithScene:scene error:error];
}

MTKView* aura::make_metal_gameplay(std::unique_ptr<GameplaySession> game, NSError** error) {
    try {
        if (!game) { previewError(error, @"Missing gameplay session."); return nil; }
        AuraMeshPreviewView* view = [[AuraMeshPreviewView alloc] initWithScene:game->frame() error:error];
        if (view) [view attachGame:std::move(game)];
        return view;
    } catch (const std::exception& e) {
        previewError(error, [NSString stringWithUTF8String:e.what()] ?: @"Gameplay initialization failed.");
        return nil;
    }
}
