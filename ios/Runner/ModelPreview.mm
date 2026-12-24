#import "ModelPreview.h"
#include "aura/world.hpp"
#include "aura/gameplay_session.hpp"
#include "../../native/platform/ios/mesh_preview_metal.hpp"

#include <fstream>
#include <memory>
#include <stdexcept>

namespace {
std::vector<std::uint8_t> readAsset(NSString* path) {
    constexpr std::streamoff limit = 64 * 1024 * 1024;
    std::ifstream file(path.fileSystemRepresentation, std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (size <= 0 || size > limit) {
        throw std::runtime_error("Each asset must be readable and at most 64 MiB.");
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), size) || file.peek() != std::char_traits<char>::eof()) {
        throw std::runtime_error("Asset changed while reading.");
    }
    return bytes;
}

NSError* makeError(NSString* message) {
    return [NSError errorWithDomain:@"com.auramp.preview" code:1
                           userInfo:@{NSLocalizedDescriptionKey: message}];
}
}

namespace {
void prepare(aura::PreviewScene (^loader)(void), void (^completion)(UIView*, NSError*)) {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        try {
            const auto prepared = std::make_shared<aura::PreviewScene>(loader());
            dispatch_async(dispatch_get_main_queue(), ^{
                NSError* error = nil;
                UIView* preview = aura::make_metal_preview(*prepared, &error);
                completion(preview, error);
            });
        } catch (const std::exception& error) {
            NSString* message = [NSString stringWithUTF8String:error.what()] ?: @"Asset reading failed.";
            dispatch_async(dispatch_get_main_queue(), ^{ completion(nil, makeError(message)); });
        }
    });
}
}

@implementation ModelPreview
+ (BOOL)gameDirectoryReady:(NSString*)directory {
    return [self gameDirectoryValidationError:directory] == nil;
}
+ (NSString*)gameDirectoryValidationError:(NSString*)directory {
    const auto error = aura::validate_game_assets(directory.fileSystemRepresentation);
    return error.empty() ? nil : [NSString stringWithUTF8String:error.c_str()];
}

+ (void)loadCompanion:(NSString*)directory completion:(void (^)(UIView*, NSError*))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        try {
            auto holder=std::make_shared<std::unique_ptr<aura::GameplaySession>>(
                std::make_unique<aura::GameplaySession>(directory.fileSystemRepresentation,
                    std::array<double,3>{1600,-2500,13.55},0,true));
            dispatch_async(dispatch_get_main_queue(), ^{
                NSError* error=nil;
                UIView* view=aura::make_metal_companion(std::move(*holder),&error);
                completion(view,error);
            });
        } catch (const std::exception&) {
            dispatch_async(dispatch_get_main_queue(), ^{
                completion(nil,makeError(@"Companion renderer could not load local game assets."));
            });
        }
    });
}
+ (BOOL)applyCompanion:(UIView*)view sequence:(NSInteger)sequence localId:(NSInteger)localId
              actors:(NSArray<NSNumber*>*)actors {
    if (![view isKindOfClass:MTKView.class] || actors.count < 6 || actors.count > 96 ||
        actors.count % 6 != 0) return NO;
    std::array<double,96> rows{};
    for (NSUInteger i=0;i<actors.count;++i) {
        if (![actors[i] isKindOfClass:NSNumber.class]) return NO;
        rows[i]=actors[i].doubleValue;
    }
    try {
        const auto snapshot=aura::decode_mta_companion_snapshot(sequence,localId,rows.data(),actors.count);
        return snapshot && aura::apply_metal_companion((MTKView*)view,*snapshot);
    } catch (...) { return NO; }
}
+ (NSArray<NSNumber*>*)sampleCompanion:(UIView*)view {
    if (![view isKindOfClass:MTKView.class]) return nil;
    std::array<double,2> direction{};
    if (!aura::sample_metal_companion((MTKView*)view,direction)) return nil;
    return @[@(direction[0]),@(direction[1])];
}

+ (void)playServer:(NSString*)host port:(NSInteger)port nickname:(NSString*)nickname
            directory:(NSString*)directory completion:(void (^)(UIView*, NSError*))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        try {
            if (port < 1 || port > 65535) throw std::runtime_error("Invalid server port");
            const auto assetError = aura::validate_game_assets(directory.fileSystemRepresentation);
            if (!assetError.empty()) {
                NSLog(@"Aura startup validation failed: %@", [NSString stringWithUTF8String:assetError.c_str()]);
                throw std::runtime_error(assetError);
            }
            auto game = std::make_shared<std::unique_ptr<aura::GameplaySession>>(
                std::make_unique<aura::GameplaySession>(directory.fileSystemRepresentation,
                    std::array<double, 3>{0, 0, 0}, 0, true));
            dispatch_async(dispatch_get_main_queue(), ^{
                NSError* error = nil;
                auto* view = aura::make_metal_gameplay(std::move(*game), &error);
                if (view) {
                    try {
                        aura::configure_metal_multiplayer(view,
                            {host.UTF8String, static_cast<std::uint16_t>(port)}, nickname.UTF8String);
                    } catch (const std::exception& failure) {
                        completion(nil, makeError([NSString stringWithUTF8String:failure.what()] ?: @"Could not start multiplayer."));
                        return;
                    }
                }
                completion(view, error);
            });
        } catch (const std::exception& failure) {
            NSString* message = [NSString stringWithUTF8String:failure.what()] ?: @"Gameplay loading failed.";
            dispatch_async(dispatch_get_main_queue(), ^{ completion(nil, makeError(message)); });
        }
    });
}

+ (void)loadDff:(NSString*)dff txd:(NSString*)txd
     completion:(void (^)(UIView*, NSError*))completion {
    prepare(^aura::PreviewScene {
        const auto meshBytes = readAsset(dff);
        const auto textureBytes = readAsset(txd);
        const auto scene = aura::rw::read_dff_scene({meshBytes.data(), meshBytes.size()});
        return aura::make_preview_scene(scene,
            aura::rw::read_txd({textureBytes.data(), textureBytes.size()}));
    }, completion);
}

+ (void)loadIde:(NSString*)ide ipl:(NSString*)ipl img:(NSString*)img
     completion:(void (^)(UIView*, NSError*))completion {
    prepare(^aura::PreviewScene {
        return aura::preview_world_files(ide.fileSystemRepresentation,
                                         ipl.fileSystemRepresentation, img.fileSystemRepresentation);
    }, completion);
}
+ (void)playIde:(NSString*)ide ipl:(NSString*)ipl img:(NSString*)img cols:(NSArray<NSString*>*)cols
              x:(double)x y:(double)y z:(double)z interior:(NSInteger)interior
              dff:(NSString*)dff txd:(NSString*)txd ifp:(NSString*)ifp
              vehicleDff:(NSString*)vehicleDff vehicleTxd:(NSString*)vehicleTxd
     completion:(void (^)(UIView*, NSError*))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        try {
            if(cols.count==0 || cols.count>32 || interior<0 || interior>255)
                throw std::runtime_error("Invalid gameplay assets");
            std::vector<std::string> paths;
            for(NSString* col in cols) paths.emplace_back(col.fileSystemRepresentation);
            auto holder=std::make_shared<std::unique_ptr<aura::GameplaySession>>(
                std::make_unique<aura::GameplaySession>(ide.fileSystemRepresentation,ipl.fileSystemRepresentation,
                    img.fileSystemRepresentation,paths,std::array<double,3>{x,y,z},static_cast<unsigned>(interior)));
            if(bool(dff)!=bool(txd))throw std::runtime_error("Select both character files");
            if(ifp&&!dff)throw std::runtime_error("Animation requires character files");
            if(ifp)(*holder)->load_animated_dff(dff.fileSystemRepresentation,txd.fileSystemRepresentation,ifp.fileSystemRepresentation);
            else if(dff)(*holder)->load_character(dff.fileSystemRepresentation,txd.fileSystemRepresentation);
            if(bool(vehicleDff)!=bool(vehicleTxd))throw std::runtime_error("Select both vehicle files");
            if(vehicleDff)(*holder)->load_vehicle(1,vehicleDff.fileSystemRepresentation,vehicleTxd.fileSystemRepresentation);
            dispatch_async(dispatch_get_main_queue(), ^{
                NSError* error=nil;
                UIView* view=aura::make_metal_gameplay(std::move(*holder),&error);
                completion(view,error);
            });
        } catch(const std::exception& e) {
            NSString* message=[NSString stringWithUTF8String:e.what()] ?: @"Gameplay loading failed.";
            dispatch_async(dispatch_get_main_queue(), ^{completion(nil,makeError(message));});
        }
    });
}

+ (void)playGameDirectory:(NSString*)directory x:(double)x y:(double)y z:(double)z interior:(NSInteger)interior
                completion:(void (^)(UIView*, NSError*))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        try {
            if (interior < 0 || interior > 255) throw std::runtime_error("Invalid gameplay interior");
            const auto assetError = aura::validate_game_assets(directory.fileSystemRepresentation);
            if (!assetError.empty()) {
                NSLog(@"Aura startup validation failed: %@", [NSString stringWithUTF8String:assetError.c_str()]);
                throw std::runtime_error(assetError);
            }
            auto holder=std::make_shared<std::unique_ptr<aura::GameplaySession>>(
                std::make_unique<aura::GameplaySession>(directory.fileSystemRepresentation,
                    std::array<double,3>{x,y,z},static_cast<unsigned>(interior)));
            dispatch_async(dispatch_get_main_queue(), ^{
                NSError* error=nil;
                UIView* view=aura::make_metal_gameplay(std::move(*holder),&error);
                completion(view,error);
            });
        } catch(const std::exception& e) {
            NSString* message=[NSString stringWithUTF8String:e.what()] ?: @"Gameplay loading failed.";
            dispatch_async(dispatch_get_main_queue(), ^{completion(nil,makeError(message));});
        }
    });
}
@end
