# Android builds

The Flutter launcher procedure is in [README.md](README.md). The native CMake target is independent of Gradle in this milestone.

Cross-compile the resource library with the Android NDK CMake toolchain, `ANDROID_ABI=arm64-v8a`, `ANDROID_PLATFORM=android-24` and `BUILD_TESTING=OFF`. NDK 28.2.13676358 and CMake 3.22.1 were verified here.

Hosted release recovery starts with configuring the Android SDK command-line tools before calling `sdkmanager`.
