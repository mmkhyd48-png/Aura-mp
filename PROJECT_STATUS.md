# Aura MP project status

## Current phase

Phases 1–3 are recorded in the prior audit. Phase 4 now has a device-only preview entry point in Aura MP for portable DFF meshes and supported TXD textures.

## Latest milestone

The shared reader now exposes `read_dff_scene` alongside the existing geometry-only API. It resolves parent frames in any file order, composes local-to-world transforms, and maps atomics to shared meshes without duplicating geometry. It rejects cyclic hierarchies, invalid references and inconsistent atomic counts. Synthetic tests cover a rotated parent, translated child, two instances of one mesh, and malformed inputs. Both host suites, ASan/UBSan, and Android ARM64 cross-compilation passed. The device preview still uses the existing geometry-only path. Mobile packages were not rebuilt for this milestone.

## Completed and verified

- Preserved the IMG v2 directory reader and Flutter launcher. Added a bounded RenderWare cursor and shared C++ mesh and RGBA8 texture types.
- DFF imports unskinned, non-native indexed geometry with one position morph target, optional normals, vertex colors and a first UV set. Frame transforms, materials, skinning and native geometry remain pending.
- TXD imports D3D9 A8R8G8B8, X8R8G8B8, DXT1 and DXT5 textures. Later mip levels are validated but only the base image is returned. Mobile-native, paletted and other codecs are pending.
- Added a flat mesh inspection projection, a MetalKit view factory and an OpenGL ES 3 draw entry point. Both consume the shared types and an explicitly selected texture. Android now has a standalone JNI-backed GLSurfaceView host for the first mesh and texture. Files & Mods → Game now opens the Android activity or the iOS MetalKit view via the existing method channel. Both read the selected local asset pair and cap file sizes at 64 MiB.
- Host Release CTest passed both suites. RenderWare and preview fixtures passed warnings-as-errors with ASan and UBSan. Android NDK compiled and linked the ARM64 GLES preview and JNI bridge. The view compiled against API 36 with javac warnings treated as errors. Hosted native checks passed on Ubuntu and macOS, including Metal cross-compilation for iOS ARM64. Flutter analyze and all five launcher tests passed locally. Synthetic device fixtures were validated against the native decoder. No preview was run on a physical device in this session.

## Build status

- [Native checks](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48914007191) passed on Linux and macOS, including the iOS ARM64 compile step.
- [Device preview builds](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48914296164) run on the private `native/device-model-preview` branch. The iOS Runner links MetalKit and produced an unsigned IPA. Archive verification confirmed the bundle ID and native preview classes. The Android SDK dependency step passed after excluding the obsolete SDK `tools` package. The [Android release build](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48914205204) succeeded and uploaded an APK. APK signature, package ID and ARM64 preview library packaging were verified. Android build inputs are identical between the two runs. The later run adds the iOS framework link settings.
- Device instructions and the supported first-mesh/first-texture preview behavior are in [BUILD_ANDROID.md](BUILD_ANDROID.md#device-preview) and [BUILD_IOS.md](BUILD_IOS.md#device-preview).

## Changed files

Latest milestone: `native/include/aura/renderware.hpp`, `native/src/renderware.cpp`, `native/tests/renderware_test.cpp`, and the device-test notes.

Previous preview milestone: `lib/main.dart`, Android Gradle/activity registration, iOS Runner bridge and Xcode project, and device-testing documentation. Existing launcher workflows and asset parsers were preserved.

## Blockers and next task

No buildable, authorized iOS engine was established by the audit. SA-MP and MTA gameplay, documented Valrise integration, and physical-device acceptance remain pending. See [Blockers](BLOCKERS.md).

**Next**: parse DFF material lists and texture-name chunks, resolve those names against the TXD dictionary, and pass the atomic world transforms and per-material geometry batches to the existing preview renderers. Physical-device verification can proceed independently on the prior preview builds. Consult the [existing license audit](LICENSE_AUDIT.md) before selecting reusable code for world streaming or physics.
