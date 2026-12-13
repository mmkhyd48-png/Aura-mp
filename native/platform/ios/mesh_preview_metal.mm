#import "mesh_preview_metal.hpp"
#include "aura/mesh_preview.hpp"
#include <exception>

@interface AuraMeshPreviewView : MTKView <MTKViewDelegate> {
    std::vector<aura::PreviewBatch> _batches;
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _pipeline;
    id<MTLDepthStencilState> _depth;
    NSMutableArray<id<MTLTexture>>* _textures;
}
- (instancetype)initWithScene:(const aura::PreviewScene&)scene
                       error:(NSError**)error;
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

    _textures = [NSMutableArray array];
    for (const auto& texture : scene.textures) {
        MTLTextureDescriptor* descriptor = [MTLTextureDescriptor
            texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
            width:texture.width height:texture.height mipmapped:NO];
        descriptor.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> metalTexture = [device newTextureWithDescriptor:descriptor];
        if (!metalTexture) {
            previewError(error, @"Metal texture allocation failed.");
            return nil;
        }
        [metalTexture replaceRegion:MTLRegionMake2D(0, 0, texture.width, texture.height) mipmapLevel:0
                      withBytes:texture.rgba.data() bytesPerRow:NSUInteger(texture.width) * 4];
        [_textures addObject:metalTexture];
    }
    self.delegate = self;
    return self;
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size {
    (void)view;
    (void)size;

}

- (void)drawInMTKView:(MTKView*)view {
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
