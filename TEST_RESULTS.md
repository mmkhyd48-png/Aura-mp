# Test results

- Native Release host CMake build and CTest passed (1 test executable). Fixtures cover case-insensitive lookup, alternate sector fields, malformed records, duplicate names and unsafe entry names.
- The same test passed with GCC warnings-as-errors and UndefinedBehaviorSanitizer. Android NDK Clang produced an AArch64 ELF object and a static library. Runtime execution on Android was not performed.
- Baseline launcher Flutter analysis and five automated tests passed. Android debug APK built and its signature was verified. The [baseline CI run](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48856511086) built an unsigned iOS IPA and stopped the Android release job at `sdkmanager`.

## RenderWare and previews

Two host CTest suites passed. ASan/UBSan passed the RenderWare fixtures, including nested range overruns, malformed geometry, D3D9 channel conversion, DXT1 transparency, DXT5 alpha, partial-block edges, and the shared preview projection. The ARM64 NDK linker produced `libaura_gl_preview.so`. The Java host compiled against Android API 36 and the JNI export was verified in the library. Metal compilation, EGL runtime, device rendering, and testing with legally obtained game assets are pending. No APK or IPA was rebuilt for this milestone.

## Device preview build checks

Native host tests and iOS ARM64 cross-compilation passed in GitHub Actions. Flutter analysis and all five launcher tests passed locally. The synthetic DFF and TXD ZIP passed native decoding and projection checks. The release APK and unsigned IPA both contain the native preview. No device or legally obtained game-asset rendering test was performed.

## Gameplay acceptance pending

When device builds support a respective subsystem, install the Android ARM64 APK or provisioned IPA(s) on Android, iPhone and iPad. Record device and build version for: launch and engine initialization, world and character rendering, character and vehicle motion, collision, audio and touch. On authorized SA-MP/open.mp and MTA servers, use two devices to check connections, player and vehicle synchronization, resource downloads, custom vehicles/maps/textures, Lua execution, and reconnect. Record install and gameplay results separately for all three device families.

## Collecting device logs

- Android: capture the on-screen error and note the device model, OS and asset filenames. After a crash, run `adb logcat -b crash -d > aura-android-crash.txt`. For a rendering error without a crash, start `adb logcat -v threadtime > aura-android-render.txt`, reproduce the issue, then stop capture with Ctrl+C.
- iPhone or iPad: use **Settings → Privacy & Security → Analytics & Improvements → Analytics Data** and share the matching Runner/Aura MP `.ips` report. For a rendering error without a crash, capture the visible message and reproduction steps.
- Share the earliest error and its nearby lines. Remove credentials, device identifiers and unrelated personal data.

## World foundation checks

- Host CTest and ASan/UBSan passed the synthetic world path. Android ARM64 compiled the native world library and GLES preview.
- Hosted Linux/macOS tests and the iOS ARM64 compile verified the perspective/depth milestone at `a3a3dd2`. Later residency and LOD changes were checked locally. [Build run](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/49113703912)
- Updated mobile packages, on-device rendering, real map assets, and gameplay were not tested.
