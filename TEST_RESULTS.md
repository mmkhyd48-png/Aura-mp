# Test results

## 2026-12-24 SA-MP compressed text and end-to-end local server

- Debug CTest: **19/19**; ASan/UBSan: **19/19** (LeakSanitizer disabled because ptrace is restricted in the sandbox). Independent compressed fixture vectors from openmultiplayer/RakNet `64d8ddb` cover empty, short, newline/tab, colour marker and long strings, exact bit counts, truncations and malformed payloads.
- **Live server:** official open.mp `v1.6.7.3218`, x86 binary run under QEMU user-mode on a Linux cloud host with local Debian i386 runtime libraries. Bound to `127.0.0.1:27777`, announce disabled; no external clients connected. Built `native/tests/fixtures/samp_vehicle_live.pwn` with the release's Pawn compiler and ran `samp_live_test 27777 --vehicle-fixture`.
- Verified two native Aura sessions authenticated, spawned, exchanged chat, packet 207 player state and packet 200 vehicle state. Received a split RPC 61 dialog containing exactly 2399 'A' bytes, returned RPC 62 and decoded the server's RPC 93 confirmation. Also verified a global text label and a player-specific text label from the real server. This does not verify the physical mobile HUD or pre-spawn UI.
- Android NDK r28c, arm64-v8a API24 Release: `libaura_gl_preview.so` linked and identified as AArch64 Android 24. iOS Runner compile source entry verified structurally only. No paid services, GitHub Actions, APK/IPA, physical devices or public server testing.

## 2026-12-24 local blocker recovery (base ad63194)

- Native Debug build: CMake 3.31.6/GCC 14.2; **18/18 CTest suites passed**.
- AddressSanitizer + UndefinedBehaviorSanitizer: **18/18 CTest suites passed** with fail-fast settings; LeakSanitizer disabled because sandbox ptrace prevents leak detection. Leak checking itself is unverified.
- Custom MTA wire and security provider tests: 20 consecutive passes each. The fixture checks a Python-generated HMAC-SHA-256 known-answer value, incorrect key, wrong challenge, replay, legacy version, remote endpoint refusal and malformed resource metadata. It is not an official MTA Blue server.
- Android NDK r28c (28.2.13676358), ARM64-v8a, API 24, Release: native GLES/JNI library `libaura_gl_preview.so` cross-compiled and linked; `file` confirmed ELF AArch64 for Android 24. Fixed the C++20 structured-binding capture warning for C++17. This is not a packaged or installed APK.
- iOS Runner: five added file references and source phase entries resolve to existing source files. No Xcode or iPhoneOS SDK available on Linux; not an iOS build.
- No GitHub Actions, Codemagic, paid services, real public game servers, APK/IPA packaging or physical devices used.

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
