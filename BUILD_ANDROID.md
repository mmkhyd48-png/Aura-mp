# Android builds

The Flutter launcher procedure is in [README.md](README.md). The native CMake target is independent of Gradle in this milestone.

Cross-compile the resource library with the Android NDK CMake toolchain, `ANDROID_ABI=arm64-v8a`, `ANDROID_PLATFORM=android-24` and `BUILD_TESTING=OFF`. NDK 28.2.13676358 and CMake 3.22.1 were verified here.

The hosted release workflow now configures Android command-line tools before calling `sdkmanager`. The hosted SDK setup and Android release build passed after replacing the obsolete implicit tools package with platform-tools. The NDK CMake target also builds `libaura_gl_preview.so` separately from the launcher. The Java host is under `native/platform/android/java`. Device integration must package the shared library and forward lifecycle events to the GLSurfaceView.

## Device preview

Install the preview APK on an ARM64 Android device. In Aura MP, open **Files & Mods → Game → Preview DFF + TXD**. Select a DFF and the TXD that belongs to it. Each file must be at most 64 MiB. The preview currently draws the first mesh with the first supported texture, so multi-material models can show the wrong texture.

For a smoke test, extract the supplied synthetic fixture ZIP in Files and choose `aura-checker.dff` and `aura-checker.txd`. Look for a square with four colored quadrants. Test closing the preview, reopening it, and rotating the device. Report the device model, OS version, and any visible error. Use a supported, legally obtained game pair separately to test game assets.

## Map section fixture

Open **Files & Mods → Game → Preview map section** and select the fixture's `section.ide`, `section.ipl`, and `section.img` in that order. Two textured quads should appear at different placements. Repeat with a supported, legally obtained section whose mesh and texture records are in the selected IMG. Report missing assets, texture formats or crashes with the device details.
