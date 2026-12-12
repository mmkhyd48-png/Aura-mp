#import "ModelPreview.h"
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

@implementation ModelPreview
+ (void)loadDff:(NSString*)dff txd:(NSString*)txd
     completion:(void (^)(UIView*, NSError*))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        try {
            const auto meshBytes = readAsset(dff);
            const auto textureBytes = readAsset(txd);
            auto meshes = aura::rw::read_dff({meshBytes.data(), meshBytes.size()});
            auto textures = aura::rw::read_txd({textureBytes.data(), textureBytes.size()});
            if (meshes.empty() || textures.empty()) throw std::runtime_error("No mesh or texture found.");
            const auto mesh = std::make_shared<aura::rw::Mesh>(std::move(meshes.front()));
            const auto texture = std::make_shared<aura::rw::Texture>(std::move(textures.front()));
            dispatch_async(dispatch_get_main_queue(), ^{
                NSError* error = nil;
                UIView* preview = aura::make_metal_preview(*mesh, *texture, &error);
                completion(preview, error);
            });
        } catch (const std::exception& error) {
            NSString* message = [NSString stringWithUTF8String:error.what()] ?: @"Asset reading failed.";
            dispatch_async(dispatch_get_main_queue(), ^{ completion(nil, makeError(message)); });
        }
    });
}
@end
