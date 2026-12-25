// Host JVM test double: not the actual game or render driver.
#include <jni.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdlib>

static std::atomic<bool> drawing{false}, proceed{false};
static std::atomic<int> disposals{0};
extern "C" {
JNIEXPORT jlong JNICALL Java_com_auramp_preview_GameplayNative_createDiscovered(
        JNIEnv*,jclass,jstring,jdouble,jdouble,jdouble,jint,jboolean) {return 1;}
JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_draw(
        JNIEnv*,jclass,jlong handle,jdouble,jint,jint) {
    if(handle!=1)std::abort();
    drawing=true;
    while(!proceed.load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if(disposals.load()!=0)std::abort();
}
JNIEXPORT jint JNICALL Java_com_auramp_preview_GameplayNative_localHealth(JNIEnv*,jclass,jlong handle) {
    if(handle!=1||disposals.load()!=0)std::abort();
    return 100;
}
JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_destroy(JNIEnv*,jclass,jlong handle) {
    if(handle!=1||disposals.fetch_add(1)!=0)std::abort();
}
JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNativeLifecycleTest_entered(JNIEnv*,jclass) {
    return drawing.load()?JNI_TRUE:JNI_FALSE;
}
JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNativeLifecycleTest_allowReturn(JNIEnv*,jclass) {proceed=true;}
JNIEXPORT jint JNICALL Java_com_auramp_preview_GameplayNativeLifecycleTest_destroyed(JNIEnv*,jclass) {return disposals.load();}
}
