#import "mesh_preview_metal.hpp"
#include "aura/mesh_preview.hpp"
#include <exception>
#include <TargetConditionals.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#import "graphics_settings_panel.h"
#import <AVFoundation/AVFoundation.h>
#endif
#include <memory>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstring>
#include "aura/gameplay_session.hpp"
#include "aura/control_layout.hpp"
#include "resource_transport.hpp"
#include "render_math.hpp"

#if TARGET_OS_IOS
@interface AuraMinimapView : UIView
@property(nonatomic) CGFloat worldX;
@property(nonatomic) CGFloat worldY;
@property(nonatomic) CGFloat heading;
@property(nonatomic, copy) NSArray<NSValue*>* roads;
@property(nonatomic, copy) NSArray<NSDictionary*>* markers;
@end
@implementation AuraMinimapView
- (void)drawRect:(CGRect)rect {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGContextSetFillColorWithColor(c, [UIColor colorWithWhite:0 alpha:.62].CGColor);
    CGContextFillEllipseInRect(c, rect);
    CGContextSaveGState(c);
    CGContextAddEllipseInRect(c, rect);
    CGContextClip(c);
    CGContextSetStrokeColorWithColor(c, [UIColor colorWithWhite:1 alpha:.18].CGColor);
    CGContextSetLineWidth(c, 1.0);
    CGFloat midX=CGRectGetMidX(rect), midY=CGRectGetMidY(rect);
    for (CGFloat x=0; x<rect.size.width; x+=18) { CGContextMoveToPoint(c,x,0); CGContextAddLineToPoint(c,x,rect.size.height); }
    for (CGFloat y=0; y<rect.size.height; y+=18) { CGContextMoveToPoint(c,0,y); CGContextAddLineToPoint(c,rect.size.width,y); }
    CGContextStrokePath(c);
    const CGFloat scale = 0.28;
    CGContextSetStrokeColorWithColor(c, [UIColor colorWithWhite:1 alpha:.48].CGColor);
    CGContextSetLineWidth(c, 1.5);
    for (NSValue* value in self.roads) {
        CGPoint q=value.CGPointValue;
        CGFloat x=midX+(q.x-self.worldX)*scale, y=midY-(q.y-self.worldY)*scale;
        CGContextMoveToPoint(c,x-2,y); CGContextAddLineToPoint(c,x+2,y);
    }
    CGContextStrokePath(c);
    CGContextSaveGState(c); CGContextTranslateCTM(c,midX,midY); CGContextRotateCTM(c,-self.heading);
    for (NSDictionary* marker in self.markers) {
        CGPoint q=[marker[@"point"] CGPointValue];
        const uint32_t colour=[marker[@"colour"] unsignedIntValue];
        UIColor* tint=[UIColor colorWithRed:((colour>>24)&255)/255.0 green:((colour>>16)&255)/255.0 blue:((colour>>8)&255)/255.0 alpha:(colour&255)/255.0];
        CGContextSetFillColorWithColor(c, tint.CGColor);
        CGContextFillEllipseInRect(c, CGRectMake(q.x*scale-3, -q.y*scale-3, 6, 6));
    }
    CGContextRestoreGState(c);
    CGContextTranslateCTM(c, midX, midY); CGContextRotateCTM(c, -self.heading);
    CGContextSetFillColorWithColor(c, UIColor.systemBlueColor.CGColor);
    const CGFloat s=7; CGPoint p[]={{0,-s},{s,s},{0,s/2},{-s,s}}; CGContextAddLines(c,p,4); CGContextFillPath(c);
    CGContextRestoreGState(c);
}
@end
#endif

@interface AuraMeshPreviewView : MTKView <MTKViewDelegate> {
    std::unique_ptr<aura::GameplaySession> _game;
    BOOL _companionMode;
    std::unique_ptr<aura::ResourceTransport> _resourceTransport;
#if TARGET_OS_IOS
    UITouch* __weak _moveTouch;
    UITouch* __weak _lookTouch;
    UITouch* __weak _jumpTouch;
    UITouch* __weak _sprintTouch;
    UITouch* __weak _crouchTouch;
    CGPoint _moveOrigin;
    UIView* _stickBase;
    UIView* _stickKnob;
    UILabel* _jumpLabel;
    UILabel* _sprintLabel;
    UILabel* _crouchLabel;
    UILabel* _vehicleLabel;
    BOOL _driving;
    BOOL _resumeAfterInactive;
    CGFloat _lookX;
    UIButton* _settingsButton;
    UIButton* _sessionButton;
    UIButton* _chatButton;
    UILabel* _networkHud;
    AuraMinimapView* _minimap;
    NSMutableArray<NSString*>* _chatLines;
    aura::SampEndpoint _endpoint;
    std::string _nickname;
    std::chrono::steady_clock::time_point _nextHudUpdate;
    AVAudioEngine* _audioEngine;
    AVAudioSourceNode* _audioSource;
    BOOL _multiplayerEnabled;
#endif
    std::chrono::steady_clock::time_point _last;
    std::vector<aura::PreviewBatch> _batches;
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _pipeline;
    id<MTLDepthStencilState> _depth;
    id<MTLRenderPipelineState> _waterPipeline;
    id<MTLDepthStencilState> _waterDepth;
    id<MTLBuffer> _vertexBuffers[3];
    aura::PreviewLighting _lighting;
    std::vector<float> _waterVertices;
    bool _bufferInFlight[3];
    NSUInteger _bufferSlot;
    NSMutableArray<id<MTLTexture>>* _textures;
    std::vector<aura::rw::Texture> _textureSnapshot;
}
- (instancetype)initWithScene:(const aura::PreviewScene&)scene
                       error:(NSError**)error;
- (BOOL)replaceScene:(const aura::PreviewScene&)scene error:(NSError**)error;
- (void)attachGame:(std::unique_ptr<aura::GameplaySession>)game;
#if TARGET_OS_IOS
- (UILabel*)stanceLabel:(NSString*)title;
- (void)showControlSettings;
- (UIViewController*)gameplayPresenter;
- (void)updateDrawableResolution;
- (void)enableMultiplayer:(const aura::SampEndpoint&)endpoint nickname:(const std::string&)nickname;
- (void)prepareCompanionMode;
- (BOOL)applyCompanion:(const aura::MtaCompanionSnapshot&)snapshot;
- (BOOL)sampleCompanion:(std::array<double,2>&)direction;
#endif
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
    self.clearColor = MTLClearColorMake(scene.lighting.sky_top[0], scene.lighting.sky_top[1], scene.lighting.sky_top[2], 1);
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
         "struct Output { float4 position [[position]]; float2 uv; float light; float viewDistance; };\n"
         "vertex Output preview_vertex(uint i [[vertex_id]], const device float4* vertices [[buffer(0)]]) {\n"
         "  float4 v = vertices[i*2]; float4 a = vertices[i*2+1]; return {float4(v.xy, (v.z+v.w)*0.5, v.w), a.xy, a.z, max(v.w, 0.0)};\n"
         "}\n"
         "fragment float4 preview_fragment(Output input [[stage_in]], texture2d<float> atlas [[texture(0)]], constant float4& fog [[buffer(0)]]) {\n"
         "  constexpr sampler s(coord::normalized, address::repeat, filter::linear);\n"
         "  float4 base = atlas.sample(s, input.uv) * float4(float3(input.light), 1.0);\n"
         "  if (base.a < 0.05) discard_fragment();\n"
         "  float amount = clamp(1.0 - exp(-input.viewDistance * fog.w), 0.0, 0.85);\n"
         "  return mix(base, float4(fog.xyz, 1.0), amount);\n"
         "}\n"
         "fragment float4 water_fragment(Output input [[stage_in]], constant float4& tint [[buffer(0)]]) {\n"
         "  return tint;\n"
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
    pipeline.fragmentFunction = [library newFunctionWithName:@"water_fragment"];
    MTLRenderPipelineColorAttachmentDescriptor* waterColor = pipeline.colorAttachments[0];
    waterColor.blendingEnabled = YES;
    waterColor.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    waterColor.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    waterColor.sourceAlphaBlendFactor = MTLBlendFactorOne;
    waterColor.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    _waterPipeline = [device newRenderPipelineStateWithDescriptor:pipeline error:error];
    if (!_waterPipeline) return nil;

    MTLDepthStencilDescriptor* depth = [MTLDepthStencilDescriptor new];
    depth.depthCompareFunction = MTLCompareFunctionLess;
    depth.depthWriteEnabled = YES;
    _depth = [device newDepthStencilStateWithDescriptor:depth];
    depth.depthWriteEnabled = NO;
    _waterDepth = [device newDepthStencilStateWithDescriptor:depth];
    if (!_depth || !_waterDepth) {
        previewError(error, @"Metal depth state creation failed.");
        return nil;
    }

    if (![self replaceScene:scene error:error]) return nil;
    self.delegate = self;
    return self;
}

- (BOOL)replaceScene:(const aura::PreviewScene&)scene error:(NSError**)error {
    self.clearColor = MTLClearColorMake(scene.lighting.sky_top[0], scene.lighting.sky_top[1], scene.lighting.sky_top[2], 1);
    id<MTLDevice> device = self.device;
    NSMutableArray<id<MTLTexture>>* textures = [NSMutableArray array];
    std::vector<bool> used(_textureSnapshot.size(),false);
    for (const auto& texture : scene.textures) {
        bool reused=false;
        for(size_t i=0;i<_textureSnapshot.size();++i) {
            const auto& old=_textureSnapshot[i];
            if(!used[i] && (old.name==texture.name || (old.content_hash && old.content_hash==texture.content_hash)) && old.width==texture.width && old.height==texture.height && old.rgba==texture.rgba) {
                [textures addObject:_textures[i]]; used[i]=true; reused=true; break;
            }
        }
        if(reused) continue;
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
    _lighting = scene.lighting;
    _waterVertices = scene.water_vertices;
    _textureSnapshot = scene.textures;
    _batches = scene.batches;
    return YES;
}

- (void)attachGame:(std::unique_ptr<aura::GameplaySession>)game {
    _game = std::move(game);

#if TARGET_OS_IOS
    if (!_companionMode) {
        _resourceTransport = aura::make_ios_resource_transport();
        _game->set_resource_transport(_resourceTransport.get());
    }
#endif
    _last = std::chrono::steady_clock::now();
    self.enableSetNeedsDisplay = NO;
    NSUserDefaults* prefs = NSUserDefaults.standardUserDefaults;
    if (![prefs objectForKey:@"AuraTargetFPS"]) [prefs setInteger:60 forKey:@"AuraTargetFPS"];
    if (![prefs objectForKey:@"AuraGraphicsQuality"]) [prefs setInteger:1 forKey:@"AuraGraphicsQuality"];
    if (![prefs objectForKey:@"AuraRenderScale"]) [prefs setDouble:.85 forKey:@"AuraRenderScale"];
    if (![prefs objectForKey:@"AuraDrawDistance"]) [prefs setDouble:150 forKey:@"AuraDrawDistance"];
    NSInteger fps = [prefs integerForKey:@"AuraTargetFPS"];
    if (fps != 30 && fps != 60) fps = 60;
    self.preferredFramesPerSecond = fps;
    aura::GraphicsSettings graphics;
    NSInteger quality = [prefs integerForKey:@"AuraGraphicsQuality"];
    graphics.quality = quality == 0 ? aura::GraphicsQuality::low : quality == 2 ? aura::GraphicsQuality::high : quality == 3 ? aura::GraphicsQuality::custom : aura::GraphicsQuality::medium;
    graphics.target_fps = static_cast<unsigned>(fps);
    if (graphics.quality == aura::GraphicsQuality::custom) {
        graphics.render_scale = std::clamp([prefs doubleForKey:@"AuraRenderScale"], .5, 1.0);
        graphics.draw_distance = std::clamp([prefs doubleForKey:@"AuraDrawDistance"], 32.0, 1000.0);
    }
    _game->set_graphics_settings(graphics);
#if TARGET_OS_IOS
    self.autoResizeDrawable = NO;
    [self updateDrawableResolution];
    // The source node pulls PCM from the shared openSA decoder once a host has
    // loaded/opened a radio track; no platform-specific decoder is duplicated.
    if (!_companionMode) {
    _audioEngine = [[AVAudioEngine alloc] init];
    AVAudioSession* audioSession = AVAudioSession.sharedInstance;
    [audioSession setCategory:AVAudioSessionCategoryPlayback
                          mode:AVAudioSessionModeDefault
                       options:AVAudioSessionCategoryOptionMixWithOthers error:nil];
    [audioSession setActive:YES error:nil];
    __weak AuraMeshPreviewView* weakSelf = self;
    // The shared mixer produces 22050 Hz mono PCM. Declare that format
    // explicitly so AVAudioEngine handles conversion to hardware rate/layout.
    AVAudioFormat* format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:1];
    _audioSource = [[AVAudioSourceNode alloc] initWithFormat:format renderBlock:^OSStatus(BOOL* isSilence, const AudioTimeStamp*, AVAudioFrameCount frames, AudioBufferList* list) {
        if (!list || list->mNumberBuffers != 1 || !list->mBuffers[0].mData ||
            list->mBuffers[0].mNumberChannels != 1 ||
            list->mBuffers[0].mDataByteSize / sizeof(float) < frames) {
            if (list) for (UInt32 i = 0; i < list->mNumberBuffers; ++i)
                if (list->mBuffers[i].mData) std::memset(list->mBuffers[i].mData, 0, list->mBuffers[i].mDataByteSize);
            *isSilence = YES; return noErr;
        }
        auto* destination = static_cast<float*>(list->mBuffers[0].mData);
        AuraMeshPreviewView* strongSelf = weakSelf;
        if (!strongSelf || !strongSelf->_game) {
            std::fill_n(destination, frames, 0.0f); *isSilence = YES; return noErr;
        }
        std::array<std::int16_t,256> pcm{};
        bool silent = true;
        for (std::size_t offset = 0; offset < frames;) {
            const auto count = std::min<std::size_t>(pcm.size(), frames - offset);
            const auto got = std::min(count, strongSelf->_game->read_mixed_frames(pcm.data(), count));
            for (std::size_t i = 0; i < count; ++i) {
                const auto sample = i < got ? pcm[i] : 0;
                destination[offset+i] = sample / 32768.0f;
                if (sample) silent = false;
            }
            offset += count;
        }
        *isSilence = silent; return noErr;
    }];
    if (_audioSource) {
        [_audioEngine attachNode:_audioSource];
        [_audioEngine connect:_audioSource to:_audioEngine.mainMixerNode format:format];
        NSError* audioError = nil;
        if (![_audioEngine startAndReturnError:&audioError])
            NSLog(@"Aura audio unavailable: %@", audioError.localizedDescription);
    }
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(audioInterrupted:)
        name:AVAudioSessionInterruptionNotification object:audioSession];
    }
    self.multipleTouchEnabled = YES;
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(gameplayInactive:)
        name:UIApplicationWillResignActiveNotification object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(gameplayActive:)
        name:UIApplicationDidBecomeActiveNotification object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(gameplayMemoryWarning:)
        name:UIApplicationDidReceiveMemoryWarningNotification object:nil];
    _stickBase = [[UIView alloc] initWithFrame:CGRectMake(0,0,104,104)];
    _stickBase.backgroundColor = [UIColor colorWithWhite:0.15 alpha:0.45];
    _stickBase.layer.cornerRadius = 52;
    _stickBase.userInteractionEnabled = NO;
    [self addSubview:_stickBase];
    _stickKnob = [[UIView alloc] initWithFrame:CGRectMake(33,33,38,38)];
    _stickKnob.backgroundColor = [UIColor colorWithWhite:1 alpha:0.6];
    _stickKnob.layer.cornerRadius = 19;
    [_stickBase addSubview:_stickKnob];
    _jumpLabel = [[UILabel alloc] initWithFrame:CGRectMake(0,0,64,64)];
    _jumpLabel.text = @"Jump";
    _jumpLabel.textColor = UIColor.whiteColor;
    _jumpLabel.textAlignment = NSTextAlignmentCenter;
    _jumpLabel.backgroundColor = [UIColor colorWithWhite:0.15 alpha:0.55];
    _jumpLabel.layer.cornerRadius = 32;
    _jumpLabel.clipsToBounds = YES;
    _jumpLabel.userInteractionEnabled = NO;
    [self addSubview:_jumpLabel];
    _sprintLabel = [self stanceLabel:@"Run"];
    _crouchLabel = [self stanceLabel:@"Duck"];
    _vehicleLabel = [self stanceLabel:@"Enter"];
    [prefs registerDefaults:@{@"AuraDeadzone":@0.0,@"AuraSensitivity":@1.0}];
    _game->input().configure(std::clamp([prefs doubleForKey:@"AuraDeadzone"],0.0,0.5),
                             std::clamp([prefs doubleForKey:@"AuraSensitivity"],0.1,2.0));
    _settingsButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [_settingsButton setTitle:@"Controls" forState:UIControlStateNormal];
    [_settingsButton setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    _settingsButton.backgroundColor=[UIColor colorWithWhite:0.15 alpha:0.65];
    [_settingsButton addTarget:self action:@selector(showGraphicsPanel) forControlEvents:UIControlEventTouchUpInside];
    [self addSubview:_settingsButton];
    if (_companionMode) {
        _jumpLabel.hidden = YES;
        _sprintLabel.hidden = YES;
        _crouchLabel.hidden = YES;
        _vehicleLabel.hidden = YES;
        _settingsButton.hidden = YES;
    }
    [self setNeedsLayout];
#endif
    self.paused = NO;
}

#if TARGET_OS_IOS
- (void)prepareCompanionMode { _companionMode = YES; }
- (BOOL)applyCompanion:(const aura::MtaCompanionSnapshot&)snapshot {
    if (!_companionMode || !_game || self.paused || !NSThread.isMainThread) return NO;
    try { return _game->apply_mta_companion(snapshot); }
    catch (...) { return NO; }
}
- (BOOL)sampleCompanion:(std::array<double,2>&)direction {
    if (!_companionMode || !_game || self.paused || !NSThread.isMainThread) return NO;
    direction = _game->mta_companion_direction();
    return YES;
}
- (void)gameplayInactive:(NSNotification*)note {
    (void)note;
    if (!_game) return;
    _resumeAfterInactive = _resumeAfterInactive || !self.paused;
    [_audioEngine pause];
    _game->suspend();
    self.paused = YES;
    _moveTouch=nil; _lookTouch=nil; _jumpTouch=nil; _sprintTouch=nil; _crouchTouch=nil;
    _game->input().reset();
    _stickKnob.center=CGPointMake(52,52);
}
- (void)gameplayActive:(NSNotification*)note {
    (void)note;
    if (!_resumeAfterInactive || !self.window) return;
    _resumeAfterInactive = NO;
    _last = std::chrono::steady_clock::now();
    _game->resume();
    if (_multiplayerEnabled) {
        try { if (std::string(_game->samp_status()).find("Disconnected") != std::string::npos)
            _game->start_samp(_endpoint, _nickname); } catch (...) { }
    }
    if (_audioEngine && !_audioEngine.isRunning) [_audioEngine startAndReturnError:nil];
    self.paused = NO;
}
- (void)gameplayMemoryWarning:(NSNotification*)note {
    (void)note;
    if (_game) { _game->memory_warning(); NSLog(@"Aura memory warning: streamed assets released"); }
}
- (void)audioInterrupted:(NSNotification*)note {
    NSNumber* type = note.userInfo[AVAudioSessionInterruptionTypeKey];
    const auto options = [note.userInfo[AVAudioSessionInterruptionOptionKey] unsignedIntegerValue];
    if (type.unsignedIntegerValue == AVAudioSessionInterruptionTypeEnded &&
        (options & AVAudioSessionInterruptionOptionShouldResume) && !self.paused && self.window &&
        _audioEngine && !_audioEngine.isRunning)
        [_audioEngine startAndReturnError:nil];
    else if (type.unsignedIntegerValue == AVAudioSessionInterruptionTypeBegan)
        [_audioEngine pause];
}
- (UILabel*)stanceLabel:(NSString*)title {
    UILabel* label=[[UILabel alloc] initWithFrame:CGRectMake(0,0,64,64)];
    label.text=title; label.textColor=UIColor.whiteColor; label.textAlignment=NSTextAlignmentCenter;
    label.backgroundColor=[UIColor colorWithWhite:0.15 alpha:0.55]; label.layer.cornerRadius=32;
    label.clipsToBounds=YES; label.userInteractionEnabled=NO; [self addSubview:label]; return label;
}
- (void)showControlSettings {
    if(!_game) return;
    UIResponder* responder=self;
    while(responder && ![responder isKindOfClass:UIViewController.class]) responder=responder.nextResponder;
    UIViewController* host=(UIViewController*)responder;
    if(!host || host.presentedViewController) return;
    NSUserDefaults* prefs=NSUserDefaults.standardUserDefaults;
    UIAlertController* dialog=[UIAlertController alertControllerWithTitle:@"Control settings"
        message:@"Dead zone: 0–50%. Camera sensitivity: 0.1–2.0."
        preferredStyle:UIAlertControllerStyleAlert];
    [dialog addTextFieldWithConfigurationHandler:^(UITextField* field){
        field.keyboardType=UIKeyboardTypeDecimalPad;
        field.text=[NSString stringWithFormat:@"%.0f",[prefs doubleForKey:@"AuraDeadzone"]*100];
        field.placeholder=@"Dead zone (%)";
    }];
    [dialog addTextFieldWithConfigurationHandler:^(UITextField* field){
        field.keyboardType=UIKeyboardTypeDecimalPad;
        field.text=[NSString stringWithFormat:@"%.2f",[prefs doubleForKey:@"AuraSensitivity"]];
        field.placeholder=@"Camera sensitivity";
    }];
    _game->input().reset();
    _moveTouch=nil; _lookTouch=nil; _jumpTouch=nil; _sprintTouch=nil; _crouchTouch=nil;
    _stickKnob.center=CGPointMake(52,52);
    __weak AuraMeshPreviewView* weakSelf=self;
    [dialog addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Save" style:UIAlertActionStyleDefault handler:^(UIAlertAction* action){
        AuraMeshPreviewView* view=weakSelf;
        if(!view || !view->_game) return;
        double d=0,s=0;
        NSScanner* ds=[NSScanner scannerWithString:dialog.textFields[0].text ?: @""];
        NSScanner* ss=[NSScanner scannerWithString:dialog.textFields[1].text ?: @""];
        if(![ds scanDouble:&d] || !ds.isAtEnd || ![ss scanDouble:&s] || !ss.isAtEnd ||
           !std::isfinite(d)||!std::isfinite(s)||d<0||d>50||s<0.1||s>2) return;
        view->_game->input().configure(d/100,s);
        [prefs setDouble:d/100 forKey:@"AuraDeadzone"];
        [prefs setDouble:s forKey:@"AuraSensitivity"];
    }]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Graphics…" style:UIAlertActionStyleDefault handler:^(UIAlertAction* action){
        UIAlertController* menu=[UIAlertController alertControllerWithTitle:@"Graphics settings" message:@"Choose a preset or reset defaults." preferredStyle:UIAlertControllerStyleActionSheet];
        NSArray* names=@[@"Low",@"Medium",@"High",@"Custom (85%)"];
        for (NSInteger i=0;i<names.count;++i) [menu addAction:[UIAlertAction actionWithTitle:names[i] style:UIAlertActionStyleDefault handler:^(UIAlertAction* a){
            AuraMeshPreviewView* view=weakSelf; if(!view || !view->_game) return; NSUserDefaults* p=NSUserDefaults.standardUserDefaults;
            [p setInteger:i forKey:@"AuraGraphicsQuality"]; if(i==3) [p setDouble:.85 forKey:@"AuraRenderScale"];
            aura::GraphicsSettings g; g.quality=i==0?aura::GraphicsQuality::low:i==2?aura::GraphicsQuality::high:i==3?aura::GraphicsQuality::custom:aura::GraphicsQuality::medium; g.target_fps=[p integerForKey:@"AuraTargetFPS"]==30?30:60; if(i==3) g.render_scale=.85; view->_game->set_graphics_settings(g); view.preferredFramesPerSecond=g.target_fps; [view updateDrawableResolution];
        }]];
        [menu addAction:[UIAlertAction actionWithTitle:@"Reset defaults" style:UIAlertActionStyleDestructive handler:^(UIAlertAction* a){ NSUserDefaults* p=NSUserDefaults.standardUserDefaults; [p setInteger:1 forKey:@"AuraGraphicsQuality"]; [p setDouble:.85 forKey:@"AuraRenderScale"]; [p setInteger:60 forKey:@"AuraTargetFPS"]; }]];
        [menu addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]]; [host presentViewController:menu animated:YES completion:nil];
    }]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Diagnostics" style:UIAlertActionStyleDefault handler:^(UIAlertAction* action){ [self showDiagnostics]; }]];
    [host presentViewController:dialog animated:YES completion:nil];
}
- (void)showDiagnostics {
    if (!_game) return; UIViewController* host=[self gameplayPresenter]; if(!host || host.presentedViewController) return;
    UITextView* text=[[UITextView alloc] initWithFrame:CGRectZero]; text.editable=NO; const auto log=_game->diagnostic_log(); text.text=[NSString stringWithUTF8String:log.c_str()] ?: @""; text.font=[UIFont monospacedSystemFontOfSize:12 weight:UIFontWeightRegular];
    UIViewController* panel=[UIViewController new]; panel.view.backgroundColor=UIColor.systemBackgroundColor; text.translatesAutoresizingMaskIntoConstraints=NO; [panel.view addSubview:text];
    [NSLayoutConstraint activateConstraints:@[[text.leadingAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.leadingAnchor constant:16],[text.trailingAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.trailingAnchor constant:-16],[text.topAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.topAnchor constant:16],[text.bottomAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.bottomAnchor constant:-64]]];
    UIButton* copy=[UIButton buttonWithType:UIButtonTypeSystem]; [copy setTitle:@"Copy Log" forState:UIControlStateNormal]; copy.translatesAutoresizingMaskIntoConstraints=NO; [copy addAction:[UIAction actionWithHandler:^(UIAction* a){ UIPasteboard.generalPasteboard.string=text.text ?: @""; }] forControlEvents:UIControlEventTouchUpInside]; [panel.view addSubview:copy];
    UIButton* close=[UIButton buttonWithType:UIButtonTypeSystem]; [close setTitle:@"Close" forState:UIControlStateNormal]; close.translatesAutoresizingMaskIntoConstraints=NO; [close addAction:[UIAction actionWithHandler:^(UIAction* a){ [panel dismissViewControllerAnimated:YES completion:nil]; }] forControlEvents:UIControlEventTouchUpInside]; [panel.view addSubview:close];
    [NSLayoutConstraint activateConstraints:@[[copy.leadingAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.leadingAnchor constant:24],[copy.bottomAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.bottomAnchor constant:-16],[close.trailingAnchor constraintEqualToAnchor:panel.view.safeAreaLayoutGuide.trailingAnchor constant:-24],[close.bottomAnchor constraintEqualToAnchor:copy.bottomAnchor]]]; panel.modalPresentationStyle=UIModalPresentationFormSheet; [host presentViewController:panel animated:YES completion:nil];
}
- (void)showGraphicsPanel {
    if (!_game) return; UIViewController* host=[self gameplayPresenter]; if (!host || host.presentedViewController) return;
    AuraGraphicsSettingsPanel* panel=[AuraGraphicsSettingsPanel new]; panel.modalPresentationStyle=UIModalPresentationFormSheet;
    __weak AuraMeshPreviewView* weakSelf=self;
    panel.apply = ^(double scale,double distance,NSInteger fps,NSInteger preset){ AuraMeshPreviewView* view=weakSelf; if(!view||!view->_game)return; NSUserDefaults* p=NSUserDefaults.standardUserDefaults; [p setDouble:scale forKey:@"AuraRenderScale"]; [p setDouble:distance forKey:@"AuraDrawDistance"]; [p setInteger:fps forKey:@"AuraTargetFPS"]; [p setInteger:preset forKey:@"AuraGraphicsQuality"]; aura::GraphicsSettings g; g.quality=preset==0?aura::GraphicsQuality::low:preset==2?aura::GraphicsQuality::high:preset==3?aura::GraphicsQuality::custom:aura::GraphicsQuality::medium; g.render_scale=scale; g.draw_distance=distance; g.target_fps=(fps==30)?30:60; view->_game->set_graphics_settings(g); view.preferredFramesPerSecond=g.target_fps; [view updateDrawableResolution]; [view setNeedsLayout]; };
    panel.cancel = ^{};
    [host presentViewController:panel animated:YES completion:nil];
}
- (UIViewController*)gameplayPresenter {
    UIResponder* responder = self;
    while (responder && ![responder isKindOfClass:UIViewController.class])
        responder = responder.nextResponder;
    return (UIViewController*)responder;
}

- (UIButton*)networkButton:(NSString*)label action:(SEL)action {
    UIButton* button = [UIButton buttonWithType:UIButtonTypeSystem];
    [button setTitle:label forState:UIControlStateNormal];
    [button setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    button.backgroundColor = [UIColor colorWithWhite:0.15 alpha:0.65];
    [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    [self addSubview:button];
    return button;
}

- (void)enableMultiplayer:(const aura::SampEndpoint&)endpoint nickname:(const std::string&)nickname {
    _endpoint = endpoint;
    _nickname = nickname;
    _chatLines = [NSMutableArray array];
    _sessionButton = [self networkButton:@"Session" action:@selector(showNetworkSession)];
    _chatButton = [self networkButton:@"Chat" action:@selector(showChat)];
    _networkHud = [[UILabel alloc] init];
    _networkHud.font = [UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];
    _networkHud.textColor = UIColor.whiteColor;
    _networkHud.backgroundColor = [UIColor colorWithWhite:0 alpha:0.65];
    _networkHud.numberOfLines = 5;
    [self addSubview:_networkHud];
    _minimap = [[AuraMinimapView alloc] initWithFrame:CGRectZero];
    _minimap.backgroundColor = UIColor.clearColor;
    _minimap.layer.cornerRadius = 56; _minimap.clipsToBounds = YES;
    [self addSubview:_minimap];
    _game->start_samp(_endpoint, _nickname);
    _multiplayerEnabled = YES;
    [self setNeedsLayout];
}

- (void)showNetworkSession {
    UIViewController* host = [self gameplayPresenter];
    if (!host || host.presentedViewController) return;
    NSString* address = [NSString stringWithFormat:@"%s:%u", _endpoint.host.c_str(),
                         static_cast<unsigned>(_endpoint.port)];
    UIAlertController* dialog = [UIAlertController alertControllerWithTitle:address
        message:[NSString stringWithUTF8String:_game->samp_status()] preferredStyle:UIAlertControllerStyleAlert];
    __weak AuraMeshPreviewView* weakSelf = self;
    [dialog addAction:[UIAlertAction actionWithTitle:@"Reconnect" style:UIAlertActionStyleDefault handler:^(UIAlertAction*) {
        AuraMeshPreviewView* view = weakSelf;
        if (!view) return;
        try {
            if (view->_game->start_samp(view->_endpoint, view->_nickname)) [view->_chatLines removeAllObjects];
        } catch (const std::exception&) {
            [view->_chatLines addObject:@"Couldn't start the connection."];
        }
    }]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Disconnect" style:UIAlertActionStyleDestructive handler:^(UIAlertAction*) {
        AuraMeshPreviewView* view = weakSelf;
        if (!view) return;
        view->_game->disconnect_samp();
        [view->_chatLines removeAllObjects];
    }]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [host presentViewController:dialog animated:YES completion:nil];
}

- (void)showChat {
    UIViewController* host = [self gameplayPresenter];
    if (!host || host.presentedViewController) return;
    UIAlertController* dialog = [UIAlertController alertControllerWithTitle:@"Chat message"
        message:@"Messages can be up to 128 bytes." preferredStyle:UIAlertControllerStyleAlert];
    [dialog addTextFieldWithConfigurationHandler:nil];
    __weak AuraMeshPreviewView* weakSelf = self;
    __weak UIAlertController* weakDialog = dialog;
    [dialog addAction:[UIAlertAction actionWithTitle:@"Send" style:UIAlertActionStyleDefault handler:^(UIAlertAction*) {
        AuraMeshPreviewView* view = weakSelf;
        if (!view) return;
        NSString* message = [weakDialog.textFields.firstObject.text
            stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        try {
            if (!message.length || !view->_game->send_samp_chat(message.UTF8String))
                [view->_chatLines addObject:@"Couldn't send chat. Join the game and check the message length."];
        } catch (const std::exception&) { [view->_chatLines addObject:@"Couldn't send chat."]; }
    }]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [host presentViewController:dialog animated:YES completion:nil];
}

- (void)updateDrawableResolution {
    if (!_game) return;
    const CGSize size = self.bounds.size;
    const auto pixels = aura::ios_drawable_resolution(size.width, size.height,
        self.contentScaleFactor, _game->graphics_settings().render_scale);
    if (!pixels) return;
    const CGSize desired = CGSizeMake((*pixels)[0], (*pixels)[1]);
    if (!CGSizeEqualToSize(self.drawableSize, desired)) self.drawableSize = desired;
}
- (void)didMoveToWindow {
    [super didMoveToWindow];
    if (!_game) return;
    if (!self.window) {
        // Stop the realtime callback before the view/controller can release its
        // last ownership, and avoid processing gameplay while off-screen.
        [self gameplayInactive:nil];
        [_audioEngine stop];
    } else if (UIApplication.sharedApplication.applicationState == UIApplicationStateActive) {
        [self gameplayActive:nil];
    }
}
- (void)layoutSubviews {
    [super layoutSubviews];
    [self updateDrawableResolution];
    CGRect safe=UIEdgeInsetsInsetRect(self.bounds,self.safeAreaInsets);
    _settingsButton.frame=CGRectMake(safe.origin.x+8,safe.origin.y+8,88,36);
    _sessionButton.frame = CGRectMake(CGRectGetMaxX(safe) - 152, safe.origin.y + 8, 80, 36);
    _chatButton.frame = CGRectMake(CGRectGetMaxX(safe) - 68, safe.origin.y + 8, 60, 36);
    _networkHud.frame = CGRectMake(safe.origin.x + 8, safe.origin.y + 48,
                                   std::min<CGFloat>(safe.size.width - 16, 360), 104);
    _minimap.frame = CGRectMake(CGRectGetMaxX(safe)-120, CGRectGetMaxY(safe)-128, 112, 112);
    const auto layout=aura::default_controls(_driving?aura::ControlContext::driving:(_game && _game->swimming()?aura::ControlContext::swimming:aura::ControlContext::on_foot));
    for(unsigned i=0;i<layout.count;++i) {
        const auto& slot=layout.slots[i];
        CGPoint center=CGPointMake(safe.origin.x+slot.x*safe.size.width,safe.origin.y+slot.y*safe.size.height);
        if(slot.action==aura::ControlAction::movement||slot.action==aura::ControlAction::steer) _stickBase.center=center;
        if(slot.action==aura::ControlAction::jump) _jumpLabel.center=center;
        if(slot.action==aura::ControlAction::sprint||slot.action==aura::ControlAction::accelerate) _sprintLabel.center=center;
        if(slot.action==aura::ControlAction::crouch||slot.action==aura::ControlAction::brake) _crouchLabel.center=center;
        if(slot.action==aura::ControlAction::enter_exit) _vehicleLabel.center=center;
    }
}
- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (!_game) { [super touchesBegan:touches withEvent:event]; return; }
    for (UITouch* touch in touches) {
        CGPoint p = [touch locationInView:self];
        if (!_companionMode && CGRectContainsPoint(_vehicleLabel.frame,p)) { _game->input().enter_exit(); }
        else if (!_companionMode && CGRectContainsPoint(_sprintLabel.frame,p) && !_sprintTouch) {
            _sprintTouch=touch; _game->input().stance(_sprintTouch!=nil,_crouchTouch!=nil);
        } else if (!_companionMode && CGRectContainsPoint(_crouchLabel.frame,p) && !_crouchTouch) {
            _crouchTouch=touch; _game->input().stance(_sprintTouch!=nil,_crouchTouch!=nil);
        } else if (hypot(p.x-_stickBase.center.x,p.y-_stickBase.center.y)<=70 && !_moveTouch) {
            _moveTouch = touch; _moveOrigin = _stickBase.center;
        } else if (!_companionMode && !_driving && CGRectContainsPoint(_jumpLabel.frame,p) && !_jumpTouch) {
            _jumpTouch = touch; _game->input().jump(true);
        } else if (!_companionMode && !_lookTouch) {
            _lookTouch = touch; _lookX = p.x;
        }
    }
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (!_game) { [super touchesMoved:touches withEvent:event]; return; }
    for (UITouch* touch in touches) {
        CGPoint p = [touch locationInView:self];
        if (touch == _moveTouch) {
            double x=(p.x-_moveOrigin.x)/52.0,y=(p.y-_moveOrigin.y)/52.0;
            double n=std::max(1.0,std::hypot(x,y));
            _stickKnob.center=CGPointMake(52+32*x/n,52+32*y/n);
            _game->input().movement(x,_driving?0:-y);
        }
        else if (touch == _lookTouch) {
            _game->input().look((_lookX-p.x)*0.005); _lookX=p.x;
        }
    }
}
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (!_game) { [super touchesEnded:touches withEvent:event]; return; }
    for (UITouch* touch in touches) {
        if (touch == _moveTouch) { _moveTouch=nil; _stickKnob.center=CGPointMake(52,52); _game->input().movement(0,0); }
        if (touch == _lookTouch) _lookTouch=nil;
        if (touch == _sprintTouch) _sprintTouch=nil;
        if (touch == _crouchTouch) _crouchTouch=nil;
        _game->input().stance(_sprintTouch!=nil,_crouchTouch!=nil);
        if (touch == _jumpTouch) { _jumpTouch=nil; _game->input().jump(false); }
    }
}
- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self touchesEnded:touches withEvent:event];
}
#endif

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size {
    // Drawable changes are calculated from logical bounds once in layoutSubviews,
    // not from an already scaled drawable (which could recurse/shrink each event).
    (void)view;
    (void)size;
}

- (void)drawInMTKView:(MTKView*)view {
    if (_game) {
        try {
            auto now = std::chrono::steady_clock::now();
            _game->tick(std::chrono::duration<double>(now - _last).count());
            _last = now;
#if TARGET_OS_IOS
            if (_resourceTransport) {
                NSArray* paths = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES);
                NSString* cache = paths.firstObject ? [paths.firstObject stringByAppendingPathComponent:@"aura-models"] : NSTemporaryDirectory();
                _game->install_resource_results(cache.UTF8String ?: "");
            }
            if (_networkHud && now >= _nextHudUpdate) {
                _nextHudUpdate = now + std::chrono::milliseconds(250);
                for (int i = 0; i < 8; ++i) {
                    const auto message = _game->take_samp_chat();
                    if (message.empty()) break;
                    NSString* line = [[NSString alloc] initWithBytes:message.data()
                        length:message.size() encoding:NSUTF8StringEncoding];
                    if (!line) line = [[NSString alloc] initWithBytes:message.data()
                        length:message.size() encoding:NSISOLatin1StringEncoding];
                    if (line) [_chatLines addObject:line];
                }
                while (_chatLines.count > 4) [_chatLines removeObjectAtIndex:0];
                UIViewController* host = [self gameplayPresenter];
                if (host && self.window && !host.presentedViewController) {
                    if (auto dialog = _game->take_samp_dialog()) {
                        NSString* title = [NSString stringWithUTF8String:dialog->title.c_str()] ?: @"Server";
                        NSString* body = [NSString stringWithUTF8String:dialog->body.c_str()] ?: @"";
                        UIAlertController* alert = [UIAlertController alertControllerWithTitle:title
                            message:body preferredStyle:UIAlertControllerStyleAlert];
                        const bool input = dialog->style == 1 || dialog->style == 3;
                        const auto dialogId = dialog->id;
                        const bool password = dialog->style == 3;
                        if (input) {
                            [alert addTextFieldWithConfigurationHandler:^(UITextField* field) {
                                field.secureTextEntry = password;
                            }];
                        }
                        __weak AuraMeshPreviewView* weakSelf = self;
                        __weak UIAlertController* weakAlert = alert;
                        NSString* response = [NSString stringWithUTF8String:dialog->first_button.c_str()] ?: @"OK";
                        [alert addAction:[UIAlertAction actionWithTitle:response style:UIAlertActionStyleDefault handler:^(UIAlertAction*) {
                            AuraMeshPreviewView* view = weakSelf;
                            if (!view || !view->_game) return;
                            NSString* text = input ? (weakAlert.textFields.firstObject.text ?: @"") : @"";
                            try { view->_game->send_samp_dialog_response({dialogId, 1, -1, text.UTF8String ?: ""}); }
                            catch (const std::exception&) { NSLog(@"Aura dialog response failed"); }
                        }]];
                        NSString* cancel = [NSString stringWithUTF8String:dialog->second_button.c_str()];
                        if (cancel.length) {
                            [alert addAction:[UIAlertAction actionWithTitle:cancel style:UIAlertActionStyleCancel handler:^(UIAlertAction*) {
                                AuraMeshPreviewView* view = weakSelf;
                                if (!view || !view->_game) return;
                                try { view->_game->send_samp_dialog_response({dialogId, 0, -1, ""}); }
                                catch (const std::exception&) { NSLog(@"Aura dialog cancellation failed"); }
                            }]];
                        }
                        [host presentViewController:alert animated:YES completion:nil];
                    }
                }
                if (auto td = _game->take_samp_textdraw()) {
                    UILabel* label = [[UILabel alloc] initWithFrame:CGRectMake(td->x * self.bounds.size.width,
                        td->y * self.bounds.size.height, MAX(80.0, td->text_x * self.bounds.size.width), 28.0)];
                    label.text = [NSString stringWithUTF8String:td->text.c_str()] ?: @"";
                    label.textColor = [UIColor colorWithRed:((td->letter_colour >> 24) & 255) / 255.0
                        green:((td->letter_colour >> 16) & 255) / 255.0 blue:((td->letter_colour >> 8) & 255) / 255.0 alpha:(td->letter_colour & 255) / 255.0];
                    label.backgroundColor = td->box ? [UIColor colorWithWhite:0 alpha:.35] : UIColor.clearColor;
                    label.userInteractionEnabled = td->selectable;
                    if (td->selectable) {
                        label.tag = (td->player ? 2048 : 0) + td->id;
                        UITapGestureRecognizer* tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(textdrawTapped:)];
                        [label addGestureRecognizer:tap];
                    }
                    [self addSubview:label];
                    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(10 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
                        [label removeFromSuperview];
                    });
                }
                NSString* status = [NSString stringWithUTF8String:_game->samp_status()];
                NSString* stats = [NSString stringWithFormat:@"HP %u  ARM %u  $%u", _game->local_health(), _game->local_armour(), _game->local_money()];
                _networkHud.text = [[@[status, stats] arrayByAddingObjectsFromArray:_chatLines]
                    componentsJoinedByString:@"\n"];
                const auto player = _game->player();
                _minimap.worldX = player.feet[0]; _minimap.worldY = player.feet[1];
                _minimap.heading = _game->player_heading();
                const auto roads = _game->minimap_roads();
                NSMutableArray* roadValues=[NSMutableArray arrayWithCapacity:roads.size()];
                for (const auto& p : roads) [roadValues addObject:[NSValue valueWithCGPoint:CGPointMake(p[0],p[1])]];
                _minimap.roads=roadValues;
                const auto markers = _game->minimap_markers();
                NSMutableArray* markerValues=[NSMutableArray arrayWithCapacity:markers.size()];
                for (const auto& m : markers) [markerValues addObject:@{ @"point": [NSValue valueWithCGPoint:CGPointMake(m.x-_minimap.worldX,m.y-_minimap.worldY)], @"colour": @(m.colour) }];
                _minimap.markers=markerValues;
                [_minimap setNeedsDisplay];
            }
            if(_driving!=_game->driving()) {
                _driving=_game->driving();
                _moveTouch=nil; _jumpTouch=nil; _sprintTouch=nil; _crouchTouch=nil; _lookTouch=nil;
                _game->input().reset(); _stickKnob.center=CGPointMake(52,52);
                _jumpLabel.hidden=_driving; _sprintLabel.text=_driving?@"Gas":@"Run";
                _crouchLabel.text=_driving?@"Brake":@"Duck"; _vehicleLabel.text=_driving?@"Exit":@"Enter";
                [self setNeedsLayout];
            }
#endif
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
    const NSUInteger slot = _bufferSlot;
    _bufferSlot = (slot + 1) % 3;
    if (_bufferInFlight[slot]) return;
    id<MTLCommandBuffer> commands = [_queue commandBuffer];
    if (!commands) return;

    // Command encoders retain buffers, not a copy of the bytes at draw time.
    // Reserve one contiguous range per batch, including the final water pass.
    // GameplayWorld already projects the authorized WaterDat geometry through
    // the active camera. Render that stream, not screen-space modulo placeholders.
    const auto& water = _waterVertices;
    constexpr NSUInteger stride = aura::preview_vertex_floats;
    const NSUInteger limit = view.device.maxBufferLength / sizeof(float);
    NSUInteger total = water.size();
    if (total > limit || total % stride || (total / stride) % 3) return;
    for (const auto& batch : _batches) {
        if (batch.vertices.size() % stride || batch.vertices.size() > limit - total ||
            batch.texture >= _textures.count) return;
        total += batch.vertices.size();
    }
    const NSUInteger bytes = total * sizeof(float);
    if (bytes > _vertexBuffers[slot].length) {
        const NSUInteger capacity = std::max(bytes, std::min(view.device.maxBufferLength,
            std::max<NSUInteger>(4096, _vertexBuffers[slot].length * 2)));
        id<MTLBuffer> next = [view.device newBufferWithLength:capacity options:MTLResourceStorageModeShared];
        if (!next) return;
        _vertexBuffers[slot] = next;
    }
    id<MTLBuffer> buffer = _vertexBuffers[slot];
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) return;
    [encoder setRenderPipelineState:_pipeline];
    [encoder setDepthStencilState:_depth];
    struct FogParams { float x, y, z, w; } fog = {_lighting.fog_color[0], _lighting.fog_color[1],
                                                  _lighting.fog_color[2], _lighting.fog_density};
    [encoder setFragmentBytes:&fog length:sizeof(fog) atIndex:0];
    if (bytes) [encoder setVertexBuffer:buffer offset:0 atIndex:0];
    NSUInteger first = 0;
    NSUInteger bound = NSNotFound;
    const double aspect = size.width / size.height;
    auto submit = [&](const std::vector<float>& vertices, NSUInteger texture, bool fit) {
        if (vertices.empty()) return;
        float* dst = static_cast<float*>(buffer.contents) + first * stride;
        std::memcpy(dst, vertices.data(), vertices.size() * sizeof(float));
        if (fit) {
            for (NSUInteger i = 0; i < vertices.size(); i += stride) {
                dst[i] /= std::max(1.0, aspect);
                dst[i + 1] *= std::min(1.0, aspect);
            }
        }
        if (bound != texture) {
            [encoder setFragmentTexture:_textures[texture] atIndex:0];
            bound = texture;
        }
        const NSUInteger count = vertices.size() / stride;
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:count];
        first += count;
    };
    for (const auto& batch : _batches) submit(batch.vertices, batch.texture, true);
    if (!water.empty()) {
        [encoder setRenderPipelineState:_waterPipeline];
        [encoder setDepthStencilState:_waterDepth];
        const float tint[] = {_lighting.sky_bottom[0]*.35f, _lighting.sky_bottom[1]*.65f,
                              _lighting.sky_bottom[2], .48f};
        [encoder setFragmentBytes:tint length:sizeof(tint) atIndex:0];
        // The water fragment shader does not sample a texture.
        float* dst = static_cast<float*>(buffer.contents) + first * stride;
        std::memcpy(dst, water.data(), water.size()*sizeof(float));
        for (NSUInteger i = 0; i < water.size(); i += stride) {
            dst[i] /= std::max(1.0, aspect);
            dst[i+1] *= std::min(1.0, aspect);
        }
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:water.size()/stride];
    }
    [encoder endEncoding];
    [commands presentDrawable:drawable];
    // All slot state stays on the main thread, including error completions.
    __weak AuraMeshPreviewView* owner = self;
    [commands addCompletedHandler:^(id<MTLCommandBuffer> completed) {
        dispatch_async(dispatch_get_main_queue(), ^{
            AuraMeshPreviewView* renderer = owner;
            if (renderer) renderer->_bufferInFlight[slot] = false;
        });
    }];
    _bufferInFlight[slot] = true;
    [commands commit];
}

#if TARGET_OS_IOS
- (void)textdrawTapped:(UITapGestureRecognizer*)gesture {
    UILabel* label = (UILabel*)gesture.view;
    if (!_game || !label) return;
    const bool player = label.tag >= 2048;
    _game->select_samp_textdraw(static_cast<std::uint16_t>(player ? label.tag - 2048 : label.tag), player);
}
#endif
- (void)dealloc {
    [NSNotificationCenter.defaultCenter removeObserver:self];
#if TARGET_OS_IOS
    [_audioEngine stop];
    if (!_companionMode && _audioEngine) [AVAudioSession.sharedInstance setActive:NO error:nil];
#endif
    if (_game) {
        _game->disconnect_samp();
        _game->set_resource_transport(nullptr);
    }
    _resourceTransport.reset();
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

#if TARGET_OS_IOS
MTKView* aura::make_metal_companion(std::unique_ptr<GameplaySession> game, NSError** error) {
    try {
        if (!game || !game->start_mta_companion()) {
            previewError(error, @"Companion render session unavailable."); return nil;
        }
        AuraMeshPreviewView* view = [[AuraMeshPreviewView alloc] initWithScene:game->frame() error:error];
        if (view) {
            [view prepareCompanionMode];
            [view attachGame:std::move(game)];
        }
        return view;
    } catch (const std::exception&) {
        previewError(error, @"Companion renderer could not load local assets."); return nil;
    }
}
bool aura::apply_metal_companion(MTKView* view, const MtaCompanionSnapshot& snapshot) {
    return [view isKindOfClass:AuraMeshPreviewView.class] &&
           [(AuraMeshPreviewView*)view applyCompanion:snapshot];
}
bool aura::sample_metal_companion(MTKView* view, std::array<double,2>& direction) {
    return [view isKindOfClass:AuraMeshPreviewView.class] &&
           [(AuraMeshPreviewView*)view sampleCompanion:direction];
}

void aura::configure_metal_multiplayer(MTKView* view, SampEndpoint endpoint, std::string nickname) {
    [(AuraMeshPreviewView*)view enableMultiplayer:endpoint nickname:nickname];
}
#endif
