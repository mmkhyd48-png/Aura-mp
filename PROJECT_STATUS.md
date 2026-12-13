# Aura MP project status

## Gameplay branch verification

- Baseline `eba63be` on `native/gameplay-controller`. Local Release and ASan/UBSan CTest passed all four suites. Flutter analysis and all five Flutter tests passed. Android ARM64 CMake linked the GLES/JNI library and its methods matched the javac-generated declarations.
- A synthetic end-to-end session opened IDE/IPL/IMG/COL inputs, spawned on collision geometry, moved with ground contact, and emitted world, static actor and vehicle draw batches. Separate host tests exercised skinning, input, animation blend and control layout. This is CPU-side verification.
- Repaired missing animation/IFP source membership in the iOS Runner, Android cancel/pause input resets and closed-session vehicle actions, iOS inactive input/timing reset, GLES shader varying precision, mixed vehicle materials and empty-residency frame handling.
- No Apple SDK or device is available on this Linux machine. Runner source membership was checked, but Xcode compile/link and Metal execution remain unverified. Android gameplay rendering, actual assets, mobile lifecycle and touch overlays also need device testing.
- Pending functionality includes wall collision, vehicle suspension and reverse, animation clip verification against real assets, multiple IMG archives, and a playable multiplayer backend. The existing collision importer scans each COL for every matching placement and is a known loading cost.


## Gameplay controller branch

Added a portable camera-relative walker controller, edge-triggered jump input, follow camera and GameplayWorld session that refreshes existing world residency around the walker and prepares perspective frames. GameplayFiles now owns one IMG stream/index, reads bounded IDE/IPL and explicitly supplied COL files, and validates a walkable spawn before creating the session. Automatic COL discovery, efficient collision indexing and multi-archive loading remain pending. Registered host regression tests in CTest; these new tests have not yet been executed. No mobile input, collision asset discovery, character mesh rendering, skinning or device gameplay is claimed. Existing preview renderers remain unchanged.

## Current phase

Phases 1–3 are recorded in the prior audit. Phase 4 now has a device-only preview entry point in Aura MP for portable DFF meshes and supported TXD textures.

## World and gameplay foundations

- Imported pinned MIT openSA TextData, BinaryIpl, ColBounds and IfpAnim with retained notices. IDE and text/binary IPL resolve DFF/TXD records in IMG archives. The native residency window shares decoded assets, bounds load and storage budgets, resolves parent TXDs, and selects LODs when a parent text IPL and its streamed sections are provided.
- **Files & Mods → Game → Preview map section** opens a user-supplied IDE, IPL and IMG in the existing native views. It loads a limited neighborhood around the first placement, applies each instance transform and draws with perspective, depth and face lighting. The screen currently uses one archive and an auto-fit camera. A standalone binary IPL is displayed without its missing parent LOD links.
- Native COL2/3/4 triangle queries, a floor-contact walker, ANP3 IFP pose sampling and HAnim frame binding pass synthetic host tests. Sampled rotations and translations recompute frame worlds without mutating bind pose. Skin weights, palette generation and rendered deformation remain pending. They are not wired to the device preview. Wall collision, skeleton binding, input, vehicle physics and audio remain separate work.
- Host tests and Android ARM64 cross-compilation passed. Hosted macOS native compilation passed for the map preview. The [mobile build](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/49114226883) produced a verified unsigned iOS IPA with the world bridge and license notice. Android release build is in progress. Device rendering, real map assets and gameplay remain unverified.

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

**Next**: verify the map fixture and a legally supplied map section on a device. Drive the existing camera and residency APIs from mobile input, bind the walker and COL models to that world, then add skin weights and a palette to render the sampled HAnim pose. Review provenance before porting openSA vehicle physics or physics code derived from other projects. Independent SA-MP/open.mp, MTA and optional authorized Valrise compatibility remain pending.
