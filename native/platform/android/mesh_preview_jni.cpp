#include "mesh_preview_gl.hpp"

#include <jni.h>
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
        const auto meshes = aura::rw::read_dff({mesh_bytes.data(), mesh_bytes.size()});
        const auto textures = aura::rw::read_txd({texture_bytes.data(), texture_bytes.size()});
        if (meshes.empty() || textures.empty()) throw std::runtime_error("Preview asset is empty");
        // The standalone host inspects the first pair. Material binding is separate work.
        aura::draw_gl_preview(meshes.front(), textures.front(), width, height);
        return nullptr;
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) return nullptr;
        return env->NewStringUTF(error.what());
    }
}
