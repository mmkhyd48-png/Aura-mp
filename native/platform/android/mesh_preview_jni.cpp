#include "mesh_preview_gl.hpp"
#include "aura/world.hpp"

#include <jni.h>
#include <memory>
#include <stdexcept>

namespace {
std::vector<std::uint8_t> copy_asset(JNIEnv* env, jbyteArray array) {
    constexpr jsize max_size = 64 * 1024 * 1024;
    if (!array) throw std::runtime_error("Missing preview asset");
    const auto size = env->GetArrayLength(array);
    if (size <= 0 || size > max_size) throw std::runtime_error("Invalid preview asset size");
    std::vector<std::uint8_t> bytes(size);
    env->GetByteArrayRegion(array, 0, size, reinterpret_cast<jbyte*>(bytes.data()));
    if (env->ExceptionCheck()) throw std::runtime_error("Could not copy preview asset");
    return bytes;
}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_auramp_preview_MeshPreviewView_draw(
    JNIEnv* env, jclass, jbyteArray dff, jbyteArray txd, jint width, jint height) {
    try {
        const auto mesh_bytes = copy_asset(env, dff);
        const auto texture_bytes = copy_asset(env, txd);
        const auto scene = aura::rw::read_dff_scene({mesh_bytes.data(), mesh_bytes.size()});
        auto preview = aura::make_preview_scene(scene,
            aura::rw::read_txd({texture_bytes.data(), texture_bytes.size()}));
        aura::draw_gl_preview(preview, width, height);
        return nullptr;
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) return nullptr;
        return env->NewStringUTF(error.what());
    }
}

namespace {
std::string asset_path(JNIEnv* env, jstring path) {
    if (!path) throw std::runtime_error("Missing map asset path");
    const auto* chars = env->GetStringUTFChars(path, nullptr);
    if (!chars) throw std::runtime_error("Could not read map asset path");
    const auto release = [&](const char* value) { env->ReleaseStringUTFChars(path, value); };
    const std::unique_ptr<const char, decltype(release)> utf(chars, release);
    return utf.get();
}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_auramp_preview_MeshPreviewView_drawWorld(
    JNIEnv* env, jclass, jstring ide, jstring ipl, jstring img, jint width, jint height) {
    try {
        const auto frame = aura::preview_world_files(asset_path(env, ide),
            asset_path(env, ipl), asset_path(env, img));
        aura::draw_gl_preview(frame, width, height);
        return nullptr;
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) return nullptr;
        return env->NewStringUTF(error.what());
    }
}
