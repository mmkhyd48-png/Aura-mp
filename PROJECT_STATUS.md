# Aura MP project status

## Current phase

Phases 1–3 are recorded in the prior audit. Phase 4 now has a device-only preview entry point in Aura MP for portable DFF meshes and supported TXD textures.

## Latest milestone

Both preview bridges now consume `read_dff_scene`, apply atomic world transforms, and draw one batch per resolved TXD texture. DFF material slots and aliases are validated, TXD names are matched case-insensitively, and a missing named texture is reported. The flat preview retains the original geometry-only fixture path. Perspective, depth, lighting and gameplay remain pending.

Host CTest, ASan/UBSan and the Android ARM64 native build passed. Fixtures cover material aliases, missing texture errors, multiple meshes and textures, and transformed batch positions. Updated Metal integration still needs an Xcode build. The downloadable APK and IPA are prior builds, and physical-device testing remains pending.

**Engine direction:** Prefer adapting openSA’s data and streaming modules and selectively using librw codecs. Keep the existing Flutter host and mobile renderers. The upstream build probes and license limits are recorded in [Dependencies](DEPENDENCIES.md).

## Completed and verified

- Preserved the IMG v2 directory reader and Flutter launcher. Added a bounded RenderWare cursor and shared C++ mesh and RGBA8 texture types.
- DFF imports unskinned, non-native indexed geometry with one position morph target, optional normals, vertex colors and a first UV set. Frame transforms and material texture names are implemented. Skinning and native geometry remain pending.
- TXD imports D3D9 A8R8G8B8, X8R8G8B8, DXT1 and DXT5 textures. Later mip levels are validated but only the base image is returned. Mobile-native, paletted and other codecs are pending.
- Added a flat mesh inspection projection, a MetalKit view factory and an OpenGL ES 3 draw entry point. Both consume shared scene batches. Android hosts its preview in a JNI-backed GLSurfaceView. Files & Mods → Game now opens the Android activity or the iOS MetalKit view via the existing method channel. Both read the selected local asset pair and cap file sizes at 64 MiB.
- Host Release CTest passed both suites. RenderWare and preview fixtures passed warnings-as-errors with ASan and UBSan. Android NDK compiled and linked the ARM64 GLES preview and JNI bridge. The view compiled against API 36 with javac warnings treated as errors. Hosted native checks passed on Ubuntu and macOS, including Metal cross-compilation for iOS ARM64. Flutter analyze and all five launcher tests passed locally. Synthetic device fixtures were validated against the native decoder. No preview was run on a physical device in this session.

## Build status

- [Native checks](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48914007191) passed on Linux and macOS, including the iOS ARM64 compile step.
- [Device preview builds](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48914296164) run on the private `native/device-model-preview` branch. The iOS Runner links MetalKit and produced an unsigned IPA. Archive verification confirmed the bundle ID and native preview classes. The Android SDK dependency step passed after excluding the obsolete SDK `tools` package. The [Android release build](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48914205204) succeeded and uploaded an APK. APK signature, package ID and ARM64 preview library packaging were verified. Android build inputs are identical between the two runs. The later run adds the iOS framework link settings.
- Device instructions and the supported first-mesh/first-texture preview behavior are in [BUILD_ANDROID.md](BUILD_ANDROID.md#device-preview) and [BUILD_IOS.md](BUILD_IOS.md#device-preview).

## Changed files

Latest milestone: shared RenderWare and preview code, Android and iOS preview bridges, native fixture tests and engine reuse notes.

Previous preview milestone: `lib/main.dart`, Android Gradle/activity registration, iOS Runner bridge and Xcode project, and device-testing documentation. Existing launcher workflows and asset parsers were preserved.

## Blockers and next task

No buildable, authorized iOS engine was established by the audit. SA-MP and MTA gameplay, documented Valrise integration, and physical-device acceptance remain pending. See [Blockers](BLOCKERS.md).

**Next**: review provenance and licensing for a pinned openSA `TextData`/`BinaryIpl` slice, then adapt it behind an Aura world-resource interface and test an IDE/IPL-to-IMG placement fixture. Pair that with a perspective/depth rendering pass before a device-testable map build. Keep Valrise VAC optional and separate from the engine and multiplayer backends.
