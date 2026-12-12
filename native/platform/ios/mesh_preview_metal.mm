#import "mesh_preview_metal.hpp"
#include "aura/mesh_preview.hpp"
#include <exception>

@interface AuraMeshPreviewView : MTKView <MTKViewDelegate> {
    aura::rw::Mesh _mesh;
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _pipeline;
    id<MTLTexture> _texture;
    id<MTLBuffer> _vertices;
    NSUInteger _count;
    CGSize _vertexSize;
}
- (instancetype)initWithMesh:(const aura::rw::Mesh&)mesh
                     texture:(const aura::rw::Texture&)texture
                       error:(NSError**)error;
@end

static void previewError(NSError** error, NSString* message) {
    if (error) *error = [NSError errorWithDomain:@"com.auramp.mesh-preview"
                                          code:1
                                      userInfo:@{NSLocalizedDescriptionKey: message}];
}

@implementation AuraMeshPreviewView
- (instancetype)initWithMesh:(const aura::rw::Mesh&)mesh
                     texture:(const aura::rw::Texture&)texture
                       error:(NSError**)error {
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device || !aura::valid_preview_texture(texture)) {
        previewError(error, @"Preview requires Metal and a valid RGBA8 texture.");
        return nil;
    }
    try {
        (void)aura::preview_vertices(mesh, 1);
    } catch (const std::exception&) {
        previewError(error, @"Preview mesh is invalid.");
        return nil;
    }
    self = [super initWithFrame:CGRectZero device:device];
    if (!self) return nil;
    self.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    self.clearColor = MTLClearColorMake(0.06, 0.04, 0.09, 1);
    self.paused = YES;
    self.enableSetNeedsDisplay = YES;
    _mesh = mesh;
    _queue = [device newCommandQueue];
    if (!_queue) {
        previewError(error, @"Metal command queue creation failed.");
        return nil;
    }
    id<MTLLibrary> library = [device newLibraryWithSource:
        @"#include <metal_stdlib>\n"
         "using namespace metal;\n"
         "struct Output { float4 position [[position]]; float2 uv; };\n"
         "vertex Output preview_vertex(uint i [[vertex_id]], const device float4* vertices [[buffer(0)]]) {\n"
         "  float4 v = vertices[i]; return {float4(v.xy, 0.0, 1.0), v.zw};\n"
         "}\n"
         "fragment float4 preview_fragment(Output input [[stage_in]], texture2d<float> atlas [[texture(0)]]) {\n"
         "  constexpr sampler s(coord::normalized, address::repeat, filter::linear);\n"
         "  return atlas.sample(s, input.uv);\n"
         "}\n"
        options:nil error:error];
    if (!library) return nil;
    MTLRenderPipelineDescriptor* pipeline = [MTLRenderPipelineDescriptor new];
    pipeline.vertexFunction = [library newFunctionWithName:@"preview_vertex"];
    pipeline.fragmentFunction = [library newFunctionWithName:@"preview_fragment"];
    pipeline.colorAttachments[0].pixelFormat = self.colorPixelFormat;
    _pipeline = [device newRenderPipelineStateWithDescriptor:pipeline error:error];
    if (!_pipeline) return nil;

    MTLTextureDescriptor* descriptor = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
        width:texture.width height:texture.height mipmapped:NO];
    descriptor.usage = MTLTextureUsageShaderRead;
    _texture = [device newTextureWithDescriptor:descriptor];
    if (!_texture) {
        previewError(error, @"Metal texture allocation failed.");
        return nil;
    }
    [_texture replaceRegion:MTLRegionMake2D(0, 0, texture.width, texture.height) mipmapLevel:0
                  withBytes:texture.rgba.data() bytesPerRow:NSUInteger(texture.width) * 4];
    self.delegate = self;
    return self;
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size {
    (void)view;
    (void)size;
    _vertices = nil;
}

- (void)drawInMTKView:(MTKView*)view {
    const CGSize size = view.drawableSize;
    if (size.width <= 0 || size.height <= 0) return;
    if (!_vertices || !CGSizeEqualToSize(_vertexSize, size)) {
        try {
            const auto vertices = aura::preview_vertices(_mesh, size.width / size.height);
            _vertices = [view.device newBufferWithBytes:vertices.data()
                length:vertices.size() * sizeof(float) options:MTLResourceStorageModeShared];
            _count = vertices.size() / 4;
            _vertexSize = size;
        } catch (const std::exception&) {
            return;
        }
    }
    if (!_vertices) return;
    MTLRenderPassDescriptor* pass = view.currentRenderPassDescriptor;
    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!pass || !drawable) return;
    id<MTLCommandBuffer> commands = [_queue commandBuffer];
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) return;
    [encoder setRenderPipelineState:_pipeline];
    [encoder setVertexBuffer:_vertices offset:0 atIndex:0];
    [encoder setFragmentTexture:_texture atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:_count];
    [encoder endEncoding];
    [commands presentDrawable:drawable];
    [commands commit];
}
@end

MTKView* aura::make_metal_preview(const rw::Mesh& mesh, const rw::Texture& texture, NSError** error) {
    return [[AuraMeshPreviewView alloc] initWithMesh:mesh texture:texture error:error];
}
