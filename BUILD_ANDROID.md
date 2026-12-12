# Android builds

The Flutter launcher procedure is in [README.md](README.md). The native CMake target is independent of Gradle in this milestone.

Cross-compile the resource library with the Android NDK CMake toolchain, `ANDROID_ABI=arm64-v8a`, `ANDROID_PLATFORM=android-24` and `BUILD_TESTING=OFF`. NDK 28.2.13676358 and CMake 3.22.1 were verified here.

The hosted release workflow now configures Android command-line tools before calling `sdkmanager`. The edited workflow has not been run. The NDK CMake target also builds `libaura_gl_preview.so` separately from the launcher. The Java host is under `native/platform/android/java`. Device integration must package the shared library and forward lifecycle events to the GLSurfaceView.
